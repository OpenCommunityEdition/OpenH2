/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/predicted_resources.h"
#include "effects/effect_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_model_definitions.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\object_definitions.cpp"

/* ---------- prototypes */

static char *format_function(long tag_index, tag_block *block, long function_index, char *buffer);
static char *format_change_color(long tag_index, tag_block *block, long change_color_index, char *buffer);
static bool object_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

GLOBAL_TAG_ENUM(global_object_change_color_enum, NUMBER_OF_CHANGE_COLOR_REFERENCES)
{
	"none",
	"A",
	"B",
	"C",
	"D"
};

GLOBAL_TAG_ENUM(global_object_function_enum, NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS + 1)
{
	"none",
	"A out",
	"B out",
	"C out",
	"D out"
};

TAG_ENUM(object_function_reference_enum, NUMBER_OF_INCOMING_OBJECT_FUNCTIONS + NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS + 1)
{
	"none",
	"A in",
	"B in",
	"C in",
	"D in",
	"A out",
	"B out",
	"C out",
	"D out"
};

TAG_ENUM(object_function_bounds_mode_enum, NUMBER_OF_OBJECT_FUNCTION_BOUNDS_MODES)
{
	"clip",
	"clip and normalize",
	"scale to fit"
};

static TAG_REFERENCE_DEFINITION(object_light_reference, LIGHT_DEFINITION_TAG);

static unsigned long object_effect_group_tags[] =
{
	CONTRAIL_DEFINITION_TAG,
	PARTICLE_SYSTEM_DEFINITION_TAG,
	EFFECT_DEFINITION_TAG,
	NONE
};

static tag_reference_definition object_effect_reference = { 0, NONE, object_effect_group_tags };

TAG_FLAGS(object_function_flags, NUMBER_OF_OBJECT_FUNCTION_DEFINITION_FLAGS)
{
	"invert#result of function is one minus actual result",
	"additive",
	"always active#function does not deactivate when at or below lower bound"
};

TAG_BLOCK(object_function_block, NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS, sizeof(object_function_definition), NULL, format_function, NULL)
{
	{ _field_long_flags, "flags", &object_function_flags },
	{ _field_real, "period:seconds#this is the period for the above function (lower values make the function oscillate quickly, higher values make it oscillate slowly)" },
	{ _field_enum, "scale period by#multiply this function by the above period", &object_function_reference_enum },
	{ _field_enum, "function", &global_periodic_functions_enum },
	{ _field_enum, "scale function by#multiply this function by the result of the above function", &object_function_reference_enum },
	{ _field_enum, "wobble function#the curve used for the wobble", &global_periodic_functions_enum },
	{ _field_real, "wobble period:seconds#the length of time it takes for the magnitude of this function to complete a wobble" },
	{ _field_real, "wobble magnitude:percent#the amount of random wobble in the magnitude" },
	{ _field_real_fraction, "square wave threshold#if non-zero, all values above the square wave threshold are snapped to 1.0, and all values below it are snapped to 0.0 to create a square wave." },
	{ _field_short_integer, "step count#the number of discrete values to snap to (e.g., a step count of 5 would snap the function to 0.00,0.25,0.50,0.75 or 1.00)" },
	{ _field_enum, "map to", &global_transition_functions_enum },
	{ _field_short_integer, "sawtooth count#the number of times this function should repeat (e.g., a sawtooth count of 5 would give the function a value of 1.0 at each of 0.25,0.50,0.75 as well as at 1.0" },
	{ _field_enum, "add#add this function to the final result of all of the above math", &object_function_reference_enum },
	{ _field_enum, "scale result by#multiply this function (from a weapon, vehicle, etc.) final result of all of the above math", &object_function_reference_enum },
	{ _field_enum, "bounds mode#controls how the bounds, below, are used", &object_function_bounds_mode_enum },
	{ _field_real_fraction_bounds, "bounds" },
	FIELD_PAD(4),
	FIELD_PAD(2),
	{ _field_short_block_index, "turn off with#if the specified function is off, so is this function", &object_function_block },
	{ _field_real, "scale by#applied before clip, ignored if zero" },
	FIELD_PAD(252),
	FIELD_PAD(16),
	{ _field_old_string_id, "usage" },
	FIELD_TERMINATOR
};

static unsigned long object_attachment_type_group_tags[] =
{
	LIGHT_DEFINITION_TAG,
	LIGHT_VOLUME_DEFINITION_TAG,
	CONTRAIL_DEFINITION_TAG,
	PARTICLE_SYSTEM_DEFINITION_TAG,
	EFFECT_DEFINITION_TAG,
	LOOPING_SOUND_DEFINITION_TAG,
	NONE
};

static tag_reference_definition object_attachment_type_reference = { 0, NONE, object_attachment_type_group_tags };

TAG_BLOCK(object_attachment_block, MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT, sizeof(object_attachment_definition), NULL, NULL, NULL)
{
	{ _field_tag_reference, "type^", &object_attachment_type_reference },
	{ _field_old_string_id, "marker" },
	{ _field_enum, "primary scale", &global_object_function_enum },
	{ _field_enum, "secondary scale", &global_object_function_enum },
	{ _field_enum, "change color", &global_object_change_color_enum },
	FIELD_PAD(2),
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static unsigned long const object_widget_group_tags[] =
{
	FLAG_DEFINITION_TAG,
	ANTENNA_DEFINITION_TAG,
	GLOW_DEFINITION_TAG,
	LIGHT_VOLUME_DEFINITION_TAG,
	LIGHTNING_DEFINITION_TAG,
	NONE
};

static tag_reference_definition object_widget_reference = { 0, NONE, object_widget_group_tags };

TAG_BLOCK(object_widget_block, MAXIMUM_WIDGETS_PER_OBJECT, sizeof(object_definition_widget), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference^", &object_widget_reference },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

TAG_BLOCK(object_change_color_permutations, MAXIMUM_NUMBER_OF_OBJECT_CHANGE_COLOR_PERMUTATIONS, sizeof(object_change_color_permutation), NULL, NULL, NULL)
{
	{ _field_real, "weight" },
	{ _field_real_rgb_color, "color lower bound" },
	{ _field_real_rgb_color, "color upper bound" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_FLAGS(global_rgb_interpolation_flags, 2)
{
	"blend in hsv#blends colors in hsv rather than rgb space",
	"...more colors#blends colors through more hues (goes the long way around the color wheel)"
};

TAG_BLOCK(object_change_colors, NUMBER_OF_OBJECT_CHANGE_COLORS, sizeof(object_change_color_definition), NULL, format_change_color, NULL)
{
	{ _field_enum, "darken by", &object_function_reference_enum },
	{ _field_enum, "scale by", &object_function_reference_enum },
	{ _field_long_flags, "scale flags", &global_rgb_interpolation_flags },
	{ _field_real_rgb_color, "color lower bound" },
	{ _field_real_rgb_color, "color upper bound" },
	{ _field_block, "permutations", &object_change_color_permutations },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(object_model_reference, MODEL_DEFINITION_TAG);

TAG_ENUM(object_function_mode_enum, NUMBER_OF_OBJECT_FUNCTION_MODES)
{
	"none",
	"body vitality",
	"shield vitality",
	"recent body damage",
	"recent shield damage",
	"random constant",
	"umbrella shield vitality",
	"shield stun",
	"recent umbrella shield vitality",
	"umbrella shield stun",
	"region #01 damage",
	"region #02 damage",
	"region #03 damage",
	"region #04 damage",
	"region #05 damage",
	"region #06 damage",
	"region #07 damage",
	"region #08 damage",
	"region #09 damage",
	"region #10 damage",
	"region #11 damage",
	"region #12 damage",
	"region #13 damage",
	"region #14 damage",
	"region #15 damage",
	"region #16 damage",
	"alive",
	"compass"
};

TAG_FLAGS(object_flags, NUMBER_OF_OBJECT_DEFINITION_FLAGS)
{
	"does not cast shadow",
	"unused",
	"brighter than it should be",
	"not a pathfinding obstacle"
};

TAG_GROUP(object, OBJECT_DEFINITION_TAG, 1, sizeof(object_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, object_postprocess)
{
	FIELD_PAD(2),
	{ _field_word_flags, "flags", &object_flags },
	{ _field_real, "bounding radius:world units" },
	{ _field_real_point3d, "bounding offset" },
	{ _field_real_point3d, "origin offset" },
	{ _field_real, "acceleration scale:[0,+inf]#marine 1.0, grunt 1.4, elite 0.9, hunter 0.5, etc." },
	FIELD_PAD(4),
	FIELD_PAD(52),
	{ _field_string_id, "default model variant" },
	{ _field_tag_reference, "model", &object_model_reference },
	FIELD_PAD(32),
	{ _field_tag_reference, "modifier shader", &global_shader_reference_old },
	{ _field_tag_reference, "creation effect", &global_effect_reference },
	FIELD_PAD(84),
	{ _field_real, "render bounding radius:world units#if set, this radius is used to determine if the object is visible. set it for the pelican." },
	FIELD_EXPLANATION("export to functions", ""),
	{ _field_enum, "A in", &object_function_mode_enum },
	{ _field_enum, "B in", &object_function_mode_enum },
	{ _field_enum, "C in", &object_function_mode_enum },
	{ _field_enum, "D in", &object_function_mode_enum },
	FIELD_PAD(44),
	{ _field_short_integer, "hud text message index" },
	{ _field_short_integer, "forced shader permuation index" },
	{ _field_block, "attachments", &object_attachment_block },
	{ _field_block, "widgets", &object_widget_block },
	{ _field_block, "functions", &object_function_block },
	{ _field_block, "change colors", &object_change_colors },
	{ _field_block, "predicted resources*", &predicted_resource_block },
	FIELD_TERMINATOR
};

static char const *outgoing_object_function_names[NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS] =
{
	"A out",
	"B out",
	"C out",
	"D out"
};

/* ---------- code */

static char *format_function(long tag_index, tag_block *block, long function_index, char *buffer)
{
	object_function_definition *function = TAG_BLOCK_GET_ELEMENT(block, function_index, object_function_definition);

	match_assert(THIS_FILE, 109, function_index>=0 && function_index<NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS);

	if (strlen(function->usage.get_string()))
	{
		sprintf(buffer, "%s (%s)", outgoing_object_function_names[function_index], function->usage.get_string());
	}
	else
	{
		sprintf(buffer, "%s", outgoing_object_function_names[function_index]);
	}

	return buffer;
}

static char *format_change_color(long tag_index, tag_block *block, long change_color_index, char *buffer)
{
	char const *change_color_names[NUMBER_OF_OBJECT_CHANGE_COLORS] = { "A", "B", "C", "D" };

	match_assert(THIS_FILE, 292, change_color_index>=0 && change_color_index<NUMBER_OF_OBJECT_CHANGE_COLORS);

	return strcpy(buffer, change_color_names[change_color_index]);
}

static bool object_postprocess(long tag_index, bool for_editing)
{
	object_definition *object_definition = object_definition_get(tag_index);

	object_definition->object.runtime_flags = 0;
	object_definition->object.type = object_type_from_definition_index(tag_index);

	if (!for_editing)
	{
		short change_color_index;
		short function_index;

		if (object_definition->object.bounding_radius < 0.0f)
		{
			object_definition->object.bounding_radius = 0.0f;
		}

		for (change_color_index = 0; change_color_index < object_definition->object.change_colors.count; change_color_index++)
		{
			object_change_color_definition *change_color = TAG_BLOCK_GET_ELEMENT(&object_definition->object.change_colors, change_color_index, object_change_color_definition);
			real total_weight = 0.0f;
			short permutation_index;

			if (change_color->scaled_by != 0)
			{
				SET_FLAG(object_definition->object.runtime_flags, _object_runtime_scaled_change_colors_bit, true);
			}

			for (permutation_index = 0; permutation_index < change_color->permutations.count; permutation_index++)
			{
				object_change_color_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&change_color->permutations, permutation_index, object_change_color_permutation);
				real weight = permutation->weight;

				permutation->weight += total_weight;
				total_weight += weight;
			}

			for (permutation_index = 0; permutation_index < change_color->permutations.count; permutation_index++)
			{
				object_change_color_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&change_color->permutations, permutation_index, object_change_color_permutation);

				permutation->weight = total_weight > 0.0f ? permutation->weight / total_weight : (real)(permutation_index + 1) / change_color->permutations.count;
			}
		}

		for (function_index = 0; function_index < object_definition->object.functions.count; function_index++)
		{
			object_function_definition *function = TAG_BLOCK_GET_ELEMENT(&object_definition->object.functions, function_index, object_function_definition);

			if (function->lower_bound == function->upper_bound)
			{
				function->lower_bound = 0.0f;
				function->upper_bound = 1.0f;
			}

			function->runtime_reciprocal_bounds_range = 1.0f / (function->upper_bound - function->lower_bound);
			function->runtime_reciprocal_step_count = function->step_count > 1 ? 1.0f / (function->step_count - 1) : 0.0f;
			function->runtime_reciprocal_sawtooth_count = function->sawtooth_count > 1 ? 1.0f / (function->sawtooth_count - 1) : 0.0f;

			if (function->period == 0.0f)
			{
				function->period = 1.0f;
			}

			function->runtime_one_over_period = 1.0f / function->period;
			function->function_type = PIN(function->function_type, 0, NUMBER_OF_PERIODIC_FUNCTIONS);
			function->wobble_function_type = PIN(function->wobble_function_type, 0, NUMBER_OF_PERIODIC_FUNCTIONS);
		}

		/* objects that others have to walk around need a sphere for it */
		if (TEST_FLAG(_object_mask_biped | _object_mask_vehicle | _object_mask_scenery | _object_mask_machine, object_definition->object.type)
			&& object_definition->object.model.index != NONE)
		{
			s_model_definition *model = model_definition_get(object_definition->object.model.index);

			if (model->collision_model.index != NONE)
			{
				collision_model_definition *collision_model = collision_model_definition_get(model->collision_model.index);

				if (collision_model->pathfinding_spheres.count == 0)
				{
					if (object_definition->object.type == _object_type_biped)
					{
						if (tag_block_resize(&collision_model->pathfinding_spheres, 1))
						{
							collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, 0, collision_model_pathfinding_sphere);
							biped_definition *biped = biped_definition_get(tag_index);

							sphere->node_index = NONE;
							set_real_point3d(&sphere->center, 0.0f, 0.0f, biped->biped.collision_radius);
							sphere->radius = biped->biped.collision_radius;
						}
					}
					else if (object_definition->object.bounding_radius > 0.0f)
					{
						if (tag_block_resize(&collision_model->pathfinding_spheres, 1))
						{
							collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, 0, collision_model_pathfinding_sphere);

							sphere->node_index = 0;
							sphere->center = object_definition->object.bounding_offset;
							sphere->radius = (object_definition->object.bounding_radius > 1.0f ? square_root(object_definition->object.bounding_radius) : object_definition->object.bounding_radius) * 0.75f;
						}
					}
				}
			}
		}
	}

	return true;
}
