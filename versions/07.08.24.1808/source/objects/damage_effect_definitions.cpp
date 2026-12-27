/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/function_editor_definitions.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\damage_effect_definitions.cpp"

/* ---------- structures */

struct s_rumble_frequency_definition_v1
{
	real frequency;
	real duration;
	short fade_function;
	word pad;
};

struct old_rumble_definition
{
	s_rumble_frequency_definition_v1 rumble_frequencies[NUMBER_OF_RUMBLE_FREQUENCIES];
};

/* when an effect had the same response for every player */
struct s_damage_effect_definition_v1
{
	real falloff_radius;
	real cutoff_radius;
	real cutoff_scale;
	unsigned long flags;
	real ai_stun_radius;
	real ai_stun_min;
	real ai_stun_max;
	screen_flash_definition screen_flash;
	s_rumble_frequency_definition_v1 rumble_frequencies[NUMBER_OF_RUMBLE_FREQUENCIES];
	camera_impulse_definition camera_impulse;
	camera_shake_definition camera_shake;
	tag_reference sound;
	damage_breaking_effect_definition breaking_effect;
	damage_definition damage;
};

/* ---------- prototypes */

static bool damage_effect_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool damage_effect_definition_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

extern enum_definition global_periodic_functions_enum;
extern enum_definition global_reverse_transition_functions_enum;
extern tag_reference_definition global_sound_reference;
extern tag_struct_definition mapping_function;

TAG_REFERENCE_DEFINITION(global_damage_reference, DAMAGE_EFFECT_DEFINITION_TAG);

static tag_field damage_outer_cone_angle_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field damage_outer_cone_angle_fields_v2[] =
{
	{ _field_angle, "dmg outer cone angle" },
	FIELD_TERMINATOR
};

static tag_field_set damage_outer_cone_angle_struct_block_field_sets[] =
{
	TAG_FIELD_SET(damage_outer_cone_angle_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(damage_outer_cone_angle_fields_v2, 0, NULL, sizeof(real))
};

static TAG_BLOCK_WITH_FIELD_SETS(damage_outer_cone_angle_struct_block, "damage_outer_cone_angle_struct", 1, damage_outer_cone_angle_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition damage_outer_cone_angle_struct = { "damage_outer_cone_angle_struct", 'masd', "", &damage_outer_cone_angle_struct_block };

TAG_ENUM(screen_flash_type_enum, NUMBER_OF_SCREEN_FLASH_TYPES)
{
	"none",
	"lighten",
	"darken",
	"max",
	"min",
	"invert",
	"tint"
};

TAG_ENUM(screen_flash_priority_enum, NUMBER_OF_SCREEN_FLASH_PRIORITIES)
{
	"low",
	"medium",
	"high"
};

TAG_ENUM(damage_side_effect_enum, NUMBER_OF_DAMAGE_SIDE_EFFECTS)
{
	"none",
	"harmless",
	"lethal to the unsuspecting",
	"emp"
};

TAG_ENUM(damage_category_enum, NUMBER_OF_DAMAGE_CATEGORIES)
{
	"none",
	"falling",
	"bullet",
	"grenade",
	"high explosive",
	"sniper",
	"melee",
	"flame",
	"mounted weapon",
	"vehicle",
	"plasma",
	"needle",
	"shotgun"
};

TAG_FLAGS(damage_flags, NUMBER_OF_DAMAGE_DEFINITION_FLAGS)
{
	"does not hurt owner",
	"can cause headshots",
	"pings resistant units",
	"does not hurt friends",
	"does not ping units",
	"detonates explosives",
	"only hurts shields",
	"causes flaming death",
	"damage indicators always point down",
	"skips shields",
	"only hurts one infection form",
	"obsolete, was can cause multiplayer headshots",
	"infection form pop",
	"ignore seat scale for dir. dmg",
	"forces hard ping",
	"does not hurt players"
};

TAG_FLAGS(damage_effect_flags, NUMBER_OF_DAMAGE_EFFECT_DEFINITION_FLAGS)
{
	"don't scale damage by distance",
	"area damage players only#area of effect damage only affects players"
};

TAG_STRUCT(screen_flash_definition_struct, 'SFDS', "", sizeof(struct screen_flash_definition))
{
	{ _field_enum, "type", &screen_flash_type_enum },
	{ _field_enum, "priority", &screen_flash_priority_enum },
	FIELD_USELESS_PAD(12),
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(8),
	{ _field_real_fraction, "maximum intensity:[0,1]" },
	FIELD_USELESS_PAD(4),
	{ _field_real_argb_color, "color" },
	FIELD_TERMINATOR
};

TAG_STRUCT(old_rumble_definition_struct, 'RBDS', "", sizeof(struct old_rumble_definition))
{
	{ _field_real_fraction, "frequency:[0,1]" },
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(8),
	{ _field_real_fraction, "frequency:[0,1]" },
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(8),
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

extern tag_struct_definition rumble_frequency_definition_struct;
static c_function_default_scalar_editor rumble_function_editor(rumble_frequency_definition_struct.struct_block_definition);

TAG_STRUCT(rumble_frequency_definition_struct, 'RFDS', "", sizeof(s_rumble_frequency_definition))
{
	{ _field_real, "duration:seconds" },
	{ _field_custom, "whore function", &rumble_function_editor, 'fned' },
	{ _field_struct, "dirty whore", &mapping_function },
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_STRUCT(rumble_definition_struct, 'RBDS', "", sizeof(struct s_rumble_definition))
{
	FIELD_EXPLANATION("low frequency rumble", ""),
	{ _field_struct, "low frequency rumble", &rumble_frequency_definition_struct },
	FIELD_EXPLANATION("high frequency rumble", ""),
	{ _field_struct, "high frequency rumble", &rumble_frequency_definition_struct },
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_STRUCT(damage_effect_sound_effect_definition, 'dsfx', "", sizeof(s_damage_effect_sound_effect_definition))
{
	{ _field_string_id, "effect name" },
	{ _field_real, "duration:seconds" },
	{ _field_custom, "effect scale function", &g_default_function_editor, 'fned' },
	{ _field_struct, "effect scale function", &mapping_function },
	FIELD_TERMINATOR
};

TAG_ENUM(damage_effect_player_response_type_enum, k_number_of_damage_effect_player_response_types)
{
	"shielded",
	"unshielded",
	"all"
};

TAG_BLOCK(damage_effect_player_response_block, 2, sizeof(s_damage_effect_player_response_definition), NULL, NULL, NULL)
{
	{ _field_enum, "response type", &damage_effect_player_response_type_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("screen flash", 
		"There are seven screen flash types:\n"
		"\n"
		"NONE: DST'= DST\n"
		"LIGHTEN: DST'= DST(1 - A) + C\n"
		"DARKEN: DST'= DST(1 - A) - C\n"
		"MAX: DST'= MAX[DST(1 - C), (C - A)(1-DST)]\n"
		"MIN: DST'= MIN[DST(1 - C), (C + A)(1-DST)]\n"
		"TINT: DST'= DST(1 - C) + (A*PIN[2C - 1, 0, 1] + A)(1-DST)\n"
		"INVERT: DST'= DST(1 - C) + A)\n"
		"\n"
		"In the above equations C and A represent the color and alpha of the screen flash, DST represents the color in the framebuffer before the screen flash is applied, and DST' represents the color after the screen flash is applied."),
	{ _field_struct, "screen flash*", &screen_flash_definition_struct },
	FIELD_EXPLANATION("rumble", ""),
	{ _field_struct, "rumble*", &rumble_definition_struct },
	FIELD_EXPLANATION("sound effect", ""),
	{ _field_struct, "sound effect", &damage_effect_sound_effect_definition },
	FIELD_USELESS_PAD(24),
	FIELD_TERMINATOR
};

static tag_field damage_effect_fields_v1[] =
{
	{ _field_real_bounds, "radius:world units" },
	{ _field_real_fraction, "cutoff scale:[0,1]" },
	{ _field_long_flags, "flags", &damage_effect_flags },
	{ _field_real, "AI stun radius:world units" },
	{ _field_real_bounds, "AI stun bounds:(0-1)" },
	FIELD_USELESS_PAD(8),
	{ _field_enum, "type", &screen_flash_type_enum },
	{ _field_enum, "priority", &screen_flash_priority_enum },
	FIELD_USELESS_PAD(12),
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(8),
	{ _field_real_fraction, "maximum intensity:[0,1]" },
	FIELD_USELESS_PAD(4),
	{ _field_real_argb_color, "color" },
	{ _field_real_fraction, "frequency:[0,1]" },
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(8),
	{ _field_real_fraction, "frequency:[0,1]" },
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(8),
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(16),
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	{ _field_angle, "rotation:degrees" },
	{ _field_real, "pushback:world units" },
	{ _field_real_bounds, "jitter:world units" },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(24),
	{ _field_real, "duration:seconds#the effect will last for this duration." },
	{ _field_enum, "falloff function#a function to envelope the effect's magnitude over time", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "random translation:world units#random translation in all directions" },
	{ _field_angle, "random rotation:degrees#random rotation in all directions" },
	FIELD_USELESS_PAD(12),
	{ _field_enum, "wobble function#a function to perturb the effect's behavior over time", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "wobble function period:seconds" },
	{ _field_real_fraction, "wobble weight#a value of 0.0 signifies that the wobble function has no effect; a value of 1.0 signifies that the effect will not be felt when the wobble function's value is zero." },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(28),
	{ _field_tag_reference, "sound", &global_sound_reference },
	FIELD_USELESS_PAD(112),
	{ _field_real, "forward velocity:world units per second" },
	{ _field_real, "forward radius:world units" },
	{ _field_real, "forward exponent" },
	FIELD_USELESS_PAD(12),
	{ _field_real, "outward velocity:world units per second" },
	{ _field_real, "outward radius:world units" },
	{ _field_real, "outward exponent" },
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("damage", ""),
	{ _field_enum, "side effect", &damage_side_effect_enum },
	{ _field_enum, "category", &damage_category_enum },
	{ _field_long_flags, "flags", &damage_flags },
	{ _field_real, "AOE core radius:world units#if this is area of effect damage" },
	{ _field_real, "damage lower bound" },
	{ _field_real_bounds, "damage upper bound" },
	{ _field_angle, "dmg inner cone angle" },
	{ _field_struct, "blah", &damage_outer_cone_angle_struct },
	{ _field_real, "active camouflage damage:[0,1]#how much more visible this damage makes a player who is active camouflaged" },
	{ _field_real, "stun:[0,1]#amount of stun added to damaged unit" },
	{ _field_real, "maximum stun:[0,1]#damaged unit's stun will never exceed this amount" },
	{ _field_real, "stun time:seconds#duration of stun due to this damage" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "instantaneous acceleration:[0,+inf]" },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(4),
	{ _field_real, "" },
	{ _field_real, "" },
	{ _field_real, "" },
	FIELD_USELESS_PAD(140),
	{ _field_string_id, "general_damage" },
	{ _field_string_id, "specific_damage" },
	FIELD_TERMINATOR
};

static tag_field damage_effect_fields_v2[] =
{
	{ _field_real_bounds, "radius:world units" },
	{ _field_real_fraction, "cutoff scale:[0,1]" },
	{ _field_long_flags, "flags", &damage_effect_flags },
	FIELD_EXPLANATION("damage", ""),
	{ _field_enum, "side effect", &damage_side_effect_enum },
	{ _field_enum, "category", &damage_category_enum },
	{ _field_long_flags, "flags", &damage_flags },
	{ _field_real, "AOE core radius:world units#if this is area of effect damage" },
	{ _field_real, "damage lower bound" },
	{ _field_real_bounds, "damage upper bound" },
	{ _field_angle, "dmg inner cone angle" },
	{ _field_struct, "blah", &damage_outer_cone_angle_struct },
	{ _field_real, "active camouflage damage:[0,1]#how much more visible this damage makes a player who is active camouflaged" },
	{ _field_real, "stun:[0,1]#amount of stun added to damaged unit" },
	{ _field_real, "maximum stun:[0,1]#damaged unit's stun will never exceed this amount" },
	{ _field_real, "stun time:seconds#duration of stun due to this damage" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "instantaneous acceleration:[0,+inf]" },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(4),
	{ _field_real, "rider direct damage scale" },
	{ _field_real, "rider maximum transfer damage scale" },
	{ _field_real, "rider minimum transfer damage scale" },
	FIELD_USELESS_PAD(140),
	{ _field_string_id, "general_damage" },
	{ _field_string_id, "specific_damage" },
	{ _field_real, "AI stun radius:world units" },
	{ _field_real_bounds, "AI stun bounds:(0-1)" },
	{ _field_real, "shake radius" },
	{ _field_real, "EMP radius" },
	{ _field_block, "player responses", &damage_effect_player_response_block },
	FIELD_EXPLANATION("temporary camera impulse", ""),
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	{ _field_angle, "rotation:degrees" },
	{ _field_real, "pushback:world units" },
	{ _field_real_bounds, "jitter:world units" },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("camera shaking", 
		"The wobble function and weight affects how the camera shake oscilates over time.\n"
		"If the weight is one, then the wobble function completely scales the translational\n"
		"and rotational magnitudes.  The less the weight, the less the effect wobble has.\n"
		"If the wobble weight is 0 then wobble is completely ignored."),
	{ _field_real, "duration:seconds#the effect will last for this duration." },
	{ _field_enum, "falloff function#a function to envelope the effect's magnitude over time", &global_reverse_transition_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "random translation:world units#random translation in all directions" },
	{ _field_angle, "random rotation:degrees#random rotation in all directions" },
	FIELD_USELESS_PAD(12),
	{ _field_enum, "wobble function#a function to perturb the effect's behavior over time", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "wobble function period:seconds" },
	{ _field_real_fraction, "wobble weight#a value of 0.0 signifies that the wobble function has no effect; a value of 1.0 signifies that the effect will not be felt when the wobble function's value is zero." },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(20),
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("sound", ""),
	{ _field_tag_reference, "sound", &global_sound_reference },
	FIELD_USELESS_PAD(112),
	FIELD_EXPLANATION("breaking effect", 
		"Controls particle velocities when a damage effect shatters a materal.\n"
		"\n"
		"All particles created within 'forward radius' will be kicked along the\n"
		"damage direction with a speed equivalent to 'forward velocity' at the\n"
		"epicenter of the damage and 0 at the outer radius.  'Forward exponent'\n"
		"is used to modify the velocity scale.  A low exponent (like 0.5) means that\n"
		"particles between the epicenter and the radius will be kicked out with a speed\n"
		"closer to 'forward velocity' than if a higher exponent (like 2.0) was used\n"
		"\n"
		"The outward fields work in a similar way, except instead of kicking along the\n"
		"damage direction, they get kick away from the damage epicenter."),
	{ _field_real, "forward velocity:world units per second" },
	{ _field_real, "forward radius:world units" },
	{ _field_real, "forward exponent" },
	FIELD_USELESS_PAD(12),
	{ _field_real, "outward velocity:world units per second" },
	{ _field_real, "outward radius:world units" },
	{ _field_real, "outward exponent" },
	FIELD_USELESS_PAD(12),
	FIELD_TERMINATOR
};

static tag_field_set damage_effect_block_field_sets[] =
{
	TAG_FIELD_SET(damage_effect_fields_v1, 0, damage_effect_convert_v1, sizeof(s_damage_effect_definition_v1)),
	TAG_FIELD_SET(damage_effect_fields_v2, 0, NULL, sizeof(s_damage_effect_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(damage_effect_block, "damage_effect", 1, damage_effect_block_field_sets, NULL, NULL, NULL, handle_missing_damage_effect);

TAG_GROUP_WITH_BLOCK(damage_effect, DAMAGE_EFFECT_DEFINITION_TAG, 6, FLAG(_tag_group_can_be_reloaded_bit), NONE, damage_effect_definition_postprocess, damage_effect_block);

/* ---------- code */

static bool damage_effect_definition_postprocess(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		s_damage_effect_definition *damage_effect_definition = damage_effect_definition_get(tag_index);
		long player_response_index;

		match_assert(THIS_FILE, 181, damage_effect_definition);

		if (realcmp(damage_effect_definition->camera_shake.periodic_period, 0.0f))
		{
			damage_effect_definition->camera_shake.periodic_period = 1.0f;
		}

		for (player_response_index = 0; player_response_index < damage_effect_definition->player_responses.count; player_response_index++)
		{
			s_damage_effect_player_response_definition *player_response = TAG_BLOCK_GET_ELEMENT(&damage_effect_definition->player_responses, player_response_index, s_damage_effect_player_response_definition);

			if (realcmp(player_response->screen_flash.max_intensity, 0.0f))
			{
				player_response->screen_flash.max_intensity = 1.0f;
			}
		}
	}

	return true;
}

static bool damage_effect_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_damage_effect_definition_v1 *old_effect = (s_damage_effect_definition_v1 *)old_elements;
	s_damage_effect_definition *new_effect = (s_damage_effect_definition *)new_elements;

	new_effect->falloff_radius = old_effect->falloff_radius;
	new_effect->cutoff_radius = old_effect->cutoff_radius;
	new_effect->cutoff_scale = old_effect->cutoff_scale;
	new_effect->flags = old_effect->flags;
	new_effect->ai_stun_radius = old_effect->ai_stun_radius;
	new_effect->ai_stun_min = old_effect->ai_stun_min;
	new_effect->ai_stun_max = old_effect->ai_stun_max;

	if (tag_block_resize(&new_effect->player_responses, 1))
	{
		s_damage_effect_player_response_definition *player_response = TAG_BLOCK_GET_ELEMENT(&new_effect->player_responses, 0, s_damage_effect_player_response_definition);
		player_response->type = _damage_effect_player_response_type_all;
		player_response->screen_flash = old_effect->screen_flash;

		s_rumble_definition *rumble = &player_response->rumble;
		c_function_definition *functions[NUMBER_OF_RUMBLE_FREQUENCIES] =
		{
			&rumble->rumble_frequencies[_rumble_frequency_low].rumble_function,
			&rumble->rumble_frequencies[_rumble_frequency_high].rumble_function
		};

		for (long frequency_index = 0; frequency_index < NUMBER_OF_RUMBLE_FREQUENCIES; frequency_index++)
		{
			rumble->rumble_frequencies[frequency_index].time_period_in_seconds = old_effect->rumble_frequencies[frequency_index].duration;
			functions[frequency_index]->set_function_type(c_function_definition::_function_type_transition);
			functions[frequency_index]->set_ranged(false);
			functions[frequency_index]->set_function_index(0, (unsigned char)old_effect->rumble_frequencies[frequency_index].fade_function);
			functions[frequency_index]->set_amplitude_range_min(0, old_effect->rumble_frequencies[frequency_index].frequency);
			functions[frequency_index]->set_amplitude_range_max(0, 0.0f);
		}
	}

	new_effect->camera_impulse = old_effect->camera_impulse;
	new_effect->camera_shake = old_effect->camera_shake;
	new_effect->sound = old_effect->sound;
	new_effect->breaking_effect = old_effect->breaking_effect;
	new_effect->damage = old_effect->damage;

	return true;
}
