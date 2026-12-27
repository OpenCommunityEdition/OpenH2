/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/predicted_resources.h"
#include "cseries/cseries_errors.h"
#include "editor/function_editor_definitions.h"
#include "effects/effect_definitions.h"
#include "game/game_globals.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/crate_definitions.h"
#include "objects/object_constants.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_model_definitions.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\object_definitions.cpp"

enum
{
	k_maximum_object_functions = 256,
	k_maximum_number_of_attachments_per_object = 16,
	MAXIMUM_WIDGETS_PER_OBJECT = 4,
	MAXIMUM_NUMBER_OF_OBJECT_CHANGE_COLOR_INITIAL_PERMUTATIONS = 32,
	MAXIMUM_NUMBER_OF_OBJECT_CHANGE_COLOR_FUNCTIONS = 4
};

/* object_ai_properties.ai_size */
enum
{
	_object_ai_size_default = 0,
	_object_ai_size_tiny,
	_object_ai_size_small,
	_object_ai_size_medium,
	_object_ai_size_large,
	_object_ai_size_huge,
	_object_ai_size_immobile,
	NUMBER_OF_OBJECT_AI_SIZES
};

/* _object_definition.sweetener_size */
enum
{
	_object_sweetener_size_small = 0,
	_object_sweetener_size_medium,
	_object_sweetener_size_large,
	NUMBER_OF_OBJECT_SWEETENER_SIZES
};

/* ---------- structures */

struct s_old_object_function_definition
{
	long unused[19];
	string_id usage;
};

/* ---------- prototypes */

static bool object_function_postprocess(long tag_index, void *element, bool for_editing);
static void object_function_initialize(void *element);
static wchar_t *format_change_color(long tag_index, tag_block *block, long change_color_index, wchar_t *buffer, long buffer_size);
static bool object_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

/* the names of the functions that an object of this type has, for the editor of the string ids; the first knows those of the tag itself, too */
class c_object_function_string_editor;
extern c_object_function_string_editor g_object_function_string_editor;
extern c_object_function_string_editor g_object_type_function_string_editor;

extern enum_definition character_jump_height_enum;
extern tag_block_definition predicted_resource_block;
extern tag_reference_definition global_effect_reference;
extern tag_reference_definition global_material_effects_reference;
extern tag_reference_definition global_shader_reference;
extern tag_struct_definition mapping_function;

GLOBAL_TAG_ENUM(global_object_change_color_enum, NUMBER_OF_CHANGE_COLOR_REFERENCES)
{
	"none",
	"primary",
	"secondary",
	"tertiary",
	"quaternary"
};

TAG_ENUM(object_function_bounds_mode_enum, 3)
{
	"clip",
	"clip and normalize",
	"scale to fit"
};

static TAG_REFERENCE_DEFINITION(object_light_reference, LIGHT_DEFINITION_TAG);

static unsigned long object_effect_group_tags[] = { CONTRAIL_DEFINITION_TAG, EFFECT_DEFINITION_TAG, NONE };
static tag_reference_definition object_effect_reference = { 0, NONE, object_effect_group_tags };

TAG_FLAGS(object_function_flags, 4)
{
	"invert#result of function is one minus actual result",
	"mapping does not controls active#the curve mapping can make the function active/inactive",
	"always active#function does not deactivate when at or below lower bound",
	"random time offset#function offsets periodic function input by random value between 0 and 1"
};

TAG_BLOCK(old_object_function_block, 4, sizeof(s_old_object_function_definition), NULL, NULL, NULL)
{
	FIELD_PAD(76),
	{ _field_old_string_id, "" },
	FIELD_TERMINATOR
};

TAG_BLOCK_CONSTRUCTED(static, object_function_block, "object_function_block", k_maximum_object_functions, sizeof(s_object_function_definition), object_function_postprocess, NULL, object_function_initialize, NULL)
{
	{ _field_long_flags, "flags", &object_function_flags },
	{ _field_string_id, "import name", &g_object_type_function_string_editor, 'sted' },
	{ _field_string_id, "export name" },
	{ _field_string_id, "turn off with#if the specified function is off, so is this function", &g_object_type_function_string_editor, 'sted' },
	{ _field_real, "min value#function must exceed this value (after mapping) to be active 0. means do nothing" },
	{ _field_custom, "default function", &g_default_function_editor, 'fned' },
	{ _field_struct, "default function", &mapping_function },
	{ _field_string_id, "scale by" },
	FIELD_TERMINATOR
};

static unsigned long object_attachment_type_reference_group_tags[] = { LIGHT_DEFINITION_TAG, LIGHT_VOLUME_DEFINITION_TAG, LIQUID_DEFINITION_TAG, CONTRAIL_DEFINITION_TAG, EFFECT_DEFINITION_TAG, LOOPING_SOUND_DEFINITION_TAG, LENS_FLARE_DEFINITION_TAG, NONE };
static tag_reference_definition object_attachment_type_reference = { 0, NONE, object_attachment_type_reference_group_tags };

TAG_BLOCK(object_attachment_block, k_maximum_number_of_attachments_per_object, sizeof(struct object_attachment_definition), NULL, NULL, NULL)
{
	{ _field_tag_reference, "type^", &object_attachment_type_reference },
	{ _field_old_string_id, "marker" },
	FIELD_USELESS_PAD(4),
	{ _field_enum, "change color", &global_object_change_color_enum },
	FIELD_PAD(2),
	{ _field_string_id, "primary scale", &g_object_function_string_editor, 'sted' },
	{ _field_string_id, "secondary scale", &g_object_function_string_editor, 'sted' },
	FIELD_USELESS_PAD(8),
	FIELD_TERMINATOR
};

static unsigned long object_widget_reference_group_tags[] = { ANTENNA_DEFINITION_TAG, 'devo', 'whip', 'BooM', LIQUID_DEFINITION_TAG, NONE };
static tag_reference_definition object_widget_reference = { 0, NONE, object_widget_reference_group_tags };

TAG_BLOCK(object_widget_block, MAXIMUM_WIDGETS_PER_OBJECT, sizeof(struct object_definition_widget), NULL, NULL, NULL)
{
	{ _field_tag_reference, "type", &object_widget_reference },
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_BLOCK(object_change_color_initial_permutation, MAXIMUM_NUMBER_OF_OBJECT_CHANGE_COLOR_INITIAL_PERMUTATIONS, sizeof(struct object_change_color_initial_permutation), NULL, NULL, NULL)
{
	{ _field_real, "weight" },
	{ _field_real_rgb_color, "color lower bound" },
	{ _field_real_rgb_color, "color upper bound" },
	{ _field_string_id, "variant name#if empty, may be used by any model variant" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_FLAGS(global_rgb_interpolation_flags, 2)
{
	"blend in hsv#blends colors in hsv rather than rgb space",
	"...more colors#blends colors through more hues (goes the long way around the color wheel)"
};

TAG_BLOCK(object_change_color_function, MAXIMUM_NUMBER_OF_OBJECT_CHANGE_COLOR_FUNCTIONS, sizeof(struct object_change_color_function), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_long_flags, "scale flags", &global_rgb_interpolation_flags },
	{ _field_real_rgb_color, "color lower bound" },
	{ _field_real_rgb_color, "color upper bound" },
	{ _field_string_id, "darken by" },
	{ _field_string_id, "scale by" },
	FIELD_TERMINATOR
};

TAG_BLOCK(object_change_colors, k_object_change_color_count, sizeof(struct object_change_color_definition), NULL, format_change_color, NULL)
{
	FIELD_USELESS_PAD(32),
	{ _field_block, "initial permutations", &object_change_color_initial_permutation },
	{ _field_block, "functions", &object_change_color_function },
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(object_ai_size_enum, NUMBER_OF_OBJECT_AI_SIZES)
{
	"default",
	"tiny",
	"small",
	"medium",
	"large",
	"huge",
	"immobile"
};

TAG_FLAGS(object_ai_properties_flags, 3)
{
	"detroyable cover",
	"pathfinding ignore when dead",
	"dynamic cover"
};

TAG_BLOCK(object_ai_properties_block, 1, sizeof(struct object_ai_properties), NULL, NULL, NULL)
{
	{ _field_long_flags, "ai flags", &object_ai_properties_flags },
	{ _field_string_id, "ai type name#used for combat dialogue, etc." },
	FIELD_PAD(4),
	{ _field_enum, "ai size", &object_ai_size_enum },
	{ _field_enum, "leap jump speed", &character_jump_height_enum },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(object_model_reference, MODEL_DEFINITION_TAG);

TAG_ENUM(object_lightmap_shadow_mode_enum, 3)
{
	"default",
	"never",
	"always"
};

TAG_ENUM(object_sweetener_size_enum, NUMBER_OF_OBJECT_SWEETENER_SIZES)
{
	"small",
	"medium",
	"large"
};

TAG_FLAGS(object_flags, k_object_definition_flags_count)
{
	"does not cast shadow",
	"search cardinal direction lightmaps on failure",
	"unused",
	"not a pathfinding obstacle",
	"extension of parent#object passes all function values to parent and uses parent's markers",
	"does not cause collision damage",
	"early mover",
	"early mover localized physics",
	"use static massive lightmap sample#cast a fukton of rays once and store the results for lighting",
	"object scales attachments",
	"inherits player's appearance",
	"dead bipeds can't localize",
	"attach to clusters by dynamic sphere#use this for the mac gun on spacestation",
	"effects created by this object do not spawn objects in multiplayer"
};

static TAG_REFERENCE_DEFINITION(object_crate_object_reference, CRATE_DEFINITION_TAG);

TAG_GROUP(object, OBJECT_DEFINITION_TAG, 1, sizeof(struct _object_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, object_postprocess)
{
	FIELD_PAD(2),
	{ _field_word_flags, "flags", &object_flags },
	{ _field_real, "bounding radius:world units" },
	{ _field_real_point3d, "bounding offset" },
	FIELD_USELESS_PAD(12),
	{ _field_real, "acceleration scale:[0,+inf]#marine 1.0, grunt 1.4, elite 0.9, hunter 0.5, etc." },
	{ _field_enum, "lightmap shadow mode", &object_lightmap_shadow_mode_enum },
	{ _field_char_enum, "sweetener size", &object_sweetener_size_enum },
	FIELD_PAD(1),
	FIELD_PAD(4),
	FIELD_USELESS_PAD(32),
	{ _field_real, "dynamic light sphere radius#sphere to use for dynamic lights and shadows. only used if not 0" },
	{ _field_real_point3d, "dynamic light sphere offset#only used if radius not 0" },
	{ _field_string_id, "default model variant" },
	{ _field_tag_reference, "model", &object_model_reference },
	{ _field_tag_reference, "crate object", &object_crate_object_reference },
	FIELD_USELESS_PAD(16),
	{ _field_tag_reference, "modifier shader", &global_shader_reference },
	{ _field_tag_reference, "creation effect", &global_effect_reference },
	{ _field_tag_reference, "material effects", &global_material_effects_reference },
	FIELD_USELESS_PAD(24),
	{ _field_block, "ai properties", &object_ai_properties_block },
	FIELD_USELESS_PAD(24),
	{ _field_block, "functions", &object_function_block },
	FIELD_USELESS_PAD(16),
	FIELD_EXPLANATION("Applying collision damage", "for things that want to cause more or less collision damage"),
	{ _field_real, "Apply collision damage scale#0 means 1.  1 is standard scale.  Some things may want to apply more damage" },
	FIELD_EXPLANATION("Game collision damage parameters", "0 - means take default value from globals.globals"),
	{ _field_real, "min game acc (default)#0-oo" },
	{ _field_real, "max game acc (default)#0-oo" },
	{ _field_real, "min game scale (default)#0-1" },
	{ _field_real, "max game scale (default)#0-1" },
	FIELD_EXPLANATION("Absolute collision damage parameters", "0 - means take default value from globals.globals"),
	{ _field_real, "min abs acc (default)#0-oo" },
	{ _field_real, "max abs acc (default)#0-oo" },
	{ _field_real, "min abs scale (default)#0-1" },
	{ _field_real, "max abs scale (default)#0-1" },
	{ _field_short_integer, "hud text message index" },
	FIELD_PAD(2),
	{ _field_block, "attachments", &object_attachment_block },
	{ _field_block, "widgets", &object_widget_block },
	{ _field_block, "old functions", &old_object_function_block },
	{ _field_block, "change colors", &object_change_colors },
	{ _field_block, "predicted resources*", &predicted_resource_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(object_export_functions, 30)
{
	"zero",
	"one",
	"current_body_damage",
	"current_shield_damage",
	"body_vitality",
	"shield_vitality",
	"shield_depleted",
	"random_constant",
	"alive",
	"compass",
	"variant",
	"emblem_foreground_index",
	"emblem_background_index",
	"emblem_toggle_foreground",
	"emblem_foreground_map_scale_x",
	"emblem_background_map_scale_x",
	"emblem_active",
	"object_overshield_amount",
	"electrical_power",
	"all_quiet",
	"time_hours",
	"time_minutes",
	"time_seconds",
	"morse_code",
	"holiday",
	"flashlights allowed",
	"scripted_object_function_a",
	"scripted_object_function_b",
	"scripted_object_function_c",
	"scripted_object_function_d"
};

/* ---------- code */

static void object_function_initialize(void *element)
{
	s_object_function_definition *function = (s_object_function_definition *)element;

	function->function.set_clamp_range_max(1.0f);
}

static bool object_function_postprocess(long tag_index, void *element, bool for_editing)
{
	s_object_function_definition *function = (s_object_function_definition *)element;

	/* a constant of zero is a function that nobody has set */
	if (realcmp(function->function.get_clamp_range_max(), 0.0f)
		&& realcmp(function->function.get_clamp_range_min(), 0.0f)
		&& function->function.get_function_type() == c_function_definition::_function_type_identity)
	{
		function->function.set_clamp_range_max(1.0f);
	}

	return true;
}

static wchar_t *format_change_color(long tag_index, tag_block *block, long change_color_index, wchar_t *buffer, long buffer_size)
{
	char const *change_color_names[NUMBER_OF_OBJECT_CHANGE_COLORS] = { "primary", "secondary", "tertiary", "quaternary" };

	match_assert(THIS_FILE, 350, change_color_index>=0 && change_color_index<NUMBER_OF_OBJECT_CHANGE_COLORS);

	return csstrnzcpy(buffer, c_string_resource(change_color_names[change_color_index]).c_str(), buffer_size);
}

static bool object_postprocess(long tag_index, bool for_editing)
{
	object_definition *object_definition = object_definition_get(tag_index);
	match_assert(THIS_FILE, 456, object_definition);

	bool success = true;

	object_definition->object.runtime_flags = 0;
	object_definition->object.type = object_type_from_definition_index(tag_index);
	tag_block_resize(&object_definition->object.old_functions, 0);

	if (!for_editing)
	{
		s_game_globals_collision_damage *collision_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->collision_damage, 0, s_game_globals_collision_damage);

		if (object_definition->object.flags.test(_object_early_mover_localized_physics_bit))
		{
			object_definition->object.flags.set(_object_early_mover_bit, true);
		}

		if (object_definition->object.apply_collision_damage_scale <= 0.0f)
		{
			object_definition->object.apply_collision_damage_scale = 1.0f;
		}

		if (object_definition->object.minimum_game_acceleration <= 0.0f)
		{
			object_definition->object.minimum_game_acceleration = collision_damage->minimum_game_acceleration;
		}

		if (object_definition->object.maximum_game_acceleration <= 0.0f)
		{
			object_definition->object.maximum_game_acceleration = collision_damage->maximum_game_acceleration;
		}

		if (object_definition->object.minimum_game_scale <= 0.0f)
		{
			object_definition->object.minimum_game_scale = collision_damage->minimum_game_scale;
		}

		if (object_definition->object.maximum_game_scale <= 0.0f)
		{
			object_definition->object.maximum_game_scale = collision_damage->maximum_game_scale;
		}

		if (object_definition->object.minimum_absolute_acceleration <= 0.0f)
		{
			object_definition->object.minimum_absolute_acceleration = collision_damage->minimum_absolute_acceleration;
		}

		if (object_definition->object.maximum_absolute_acceleration <= 0.0f)
		{
			object_definition->object.maximum_absolute_acceleration = collision_damage->maximum_absolute_acceleration;
		}

		if (object_definition->object.minimum_absolute_scale <= 0.0f)
		{
			object_definition->object.minimum_absolute_scale = collision_damage->minimum_absolute_scale;
		}

		if (object_definition->object.maximum_absolute_scale <= 0.0f)
		{
			object_definition->object.maximum_absolute_scale = collision_damage->maximum_absolute_scale;
		}

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
			s_model_object_data *model_object_data = model_definition->model_object_data.count > 0 ? TAG_BLOCK_GET_ELEMENT(&model_definition->model_object_data, 0, s_model_object_data) : NULL;

			if (model_object_data)
			{
				if (object_definition->object.bounding_radius <= 0.0f)
				{
					object_definition->object.bounding_radius = model_object_data->bounding_sphere_radius;
					object_definition->object.bounding_offset = model_object_data->bounding_sphere_offset;
				}
				else
				{
					SET_FLAG(object_definition->object.runtime_flags, _object_runtime_user_specified_bounding_sphere_bit, true);

					if (model_object_data->bounding_sphere_radius > object_definition->object.bounding_radius * 1.25f)
					{
						error(_error_category_objects, _error_silent, "### WARNING object '%s' has a bounding sphere radius much less than its model (%f vs %f)",
							tag_get_name(tag_index),
							object_definition->object.bounding_radius,
							model_object_data->bounding_sphere_radius);
					}
				}
			}
		}

		if (object_definition->object.bounding_radius <= 0.0f)
		{
			if (object_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

				match_assert(THIS_FILE, 555, model_definition->render_model.index!=NONE || model_definition->collision_model.index!=NONE);
				error(_error_category_objects, _error_silent, "### WARNING object '%s' has no bounding radius", tag_get_name(tag_index));
			}

			object_definition->object.bounding_radius = 0.0f;
		}

		for (short change_color_index = 0; change_color_index < object_definition->object.change_colors.count; change_color_index++)
		{
			object_change_color_definition *change_color = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 570, object_definition)->object.change_colors, change_color_index, object_change_color_definition);

			if (change_color->initial_permutations.count > 0)
			{
				long permutation_index;
				bool has_weight = false;

				for (permutation_index = 0; permutation_index < change_color->initial_permutations.count; permutation_index++)
				{
					struct object_change_color_initial_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 580, change_color)->initial_permutations, permutation_index, struct object_change_color_initial_permutation);

					if (permutation->weight > 0.0f)
					{
						has_weight = true;
					}
					else
					{
						permutation->weight = 0.0f;
					}
				}

				if (!has_weight)
				{
					for (permutation_index = 0; permutation_index < change_color->initial_permutations.count; permutation_index++)
					{
						struct object_change_color_initial_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 597, change_color)->initial_permutations, permutation_index, struct object_change_color_initial_permutation);

						permutation->weight = 1.0f;
					}
				}
			}

			if (change_color->functions.count > 0)
			{
				for (long function_index = 0; function_index < change_color->functions.count; function_index++)
				{
					struct object_change_color_function *function = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 611, change_color)->functions, function_index, struct object_change_color_function);

					if (function->scaled_by != _string_id_empty_string)
					{
						SET_FLAG(object_definition->object.runtime_flags, _object_runtime_scaled_change_colors_bit, true);
					}
				}
			}
		}

		/* objects that others have to walk around need a sphere for it */
		if (TEST_FLAG(_object_mask_biped | _object_mask_vehicle | _object_mask_scenery | _object_mask_machine | _object_mask_crate, object_definition->object.type)
			&& object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

			if (model_definition->collision_model.index != NONE)
			{
				collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model_definition->collision_model.index);

				if (collision_model->pathfinding_spheres.count == 0)
				{
					if (object_definition->object.type == _object_type_biped)
					{
						if (tag_block_resize(&collision_model->pathfinding_spheres, 1))
						{
							collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, 0, collision_model_pathfinding_sphere);
							biped_definition *biped = biped_definition_get(tag_index);

							sphere->node_index = NONE;
							set_real_point3d(&sphere->center, 0.0f, 0.0f, biped->biped.physics.collision_radius);
							sphere->radius = biped->biped.physics.collision_radius;
						}
					}
					else if (object_definition->object.bounding_radius > 0.0f)
					{
						if (tag_block_resize(&collision_model->pathfinding_spheres, 1))
						{
							collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, 0, collision_model_pathfinding_sphere);

							sphere->node_index = 0;
							sphere->center = object_definition->object.bounding_offset;
							sphere->radius = object_definition->object.bounding_radius;
						}
					}
				}
			}
		}
	}

	return success;
}
