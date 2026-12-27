/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static bool damage_effect_definition_postprocess(long tag_index, bool for_editing);
static bool continuous_damage_effect_definition_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_damage_reference, DAMAGE_EFFECT_DEFINITION_TAG);

TAG_REFERENCE_DEFINITION(global_continuous_damage_reference, CONTINUOUS_DAMAGE_EFFECT_DEFINITION_TAG);

TAG_ENUM(screen_flash_type_enum, 7)
{
	"none",
	"lighten",
	"darken",
	"max",
	"min",
	"invert",
	"tint"
};

TAG_ENUM(screen_flash_priority_enum, 3)
{
	"low",
	"medium",
	"high"
};

TAG_ENUM(damage_side_effect_enum, 4)
{
	"none",
	"harmless",
	"lethal to the unsuspecting",
	"emp"
};

TAG_ENUM(damage_category_enum, 13)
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

TAG_FLAGS(damage_flags, 13)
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
	"can cause multiplayer headshots",
	"infection form pop"
};

TAG_FLAGS(damage_effect_flags, 1)
{
	"don't scale damage by distance"
};

TAG_GROUP_FULL(damage_effect, DAMAGE_EFFECT_DEFINITION_TAG, 6, sizeof(damage_effect_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, damage_effect_definition_postprocess, NULL, NULL, NULL, handle_missing_damage_effect)
{
	{ _field_real_bounds, "radius:world units" },
	{ _field_real_fraction, "cutoff scale:[0,1]" },
	{ _field_long_flags, "flags", &damage_effect_flags },
	{ _field_real, "AI stun radius:world units" },
	{ _field_real_bounds, "AI stun bounds:(0-1)" },
	FIELD_PAD(8),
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
	{ _field_enum, "type", &screen_flash_type_enum },
	{ _field_enum, "priority", &screen_flash_priority_enum },
	FIELD_PAD(12),
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_PAD(8),
	{ _field_real_fraction, "maximum intensity:[0,1]" },
	FIELD_PAD(4),
	{ _field_real_argb_color, "color" },
	FIELD_EXPLANATION("low frequency rumble", ""),
	{ _field_real_fraction, "frequency:[0,1]" },
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_PAD(8),
	FIELD_EXPLANATION("high frequency rumble", ""),
	{ _field_real_fraction, "frequency:[0,1]" },
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_PAD(8),
	FIELD_PAD(4),
	FIELD_PAD(16),
	FIELD_EXPLANATION("temporary camera impulse", ""),
	{ _field_real, "duration:seconds" },
	{ _field_enum, "fade function", &global_transition_functions_enum },
	FIELD_PAD(2),
	{ _field_angle, "rotation:degrees" },
	{ _field_real, "pushback:world units" },
	{ _field_real_bounds, "jitter:world units" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_EXPLANATION("permanent camera impulse", ""),
	{ _field_angle, "angle:degrees" },
	FIELD_PAD(4),
	FIELD_PAD(12),
	FIELD_EXPLANATION("camera shaking", ""),
	{ _field_real, "duration:seconds#the effect will last for this duration." },
	{ _field_enum, "falloff function#a function to envelope the effect's magnitude over time", &global_transition_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "random translation:world units#random translation in all directions" },
	{ _field_angle, "random rotation:degrees#random rotation in all directions" },
	FIELD_PAD(12),
	{ _field_enum, "wobble function#a function to perturb the effect's behavior over time", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "wobble function period:seconds" },
	{ _field_real_fraction, "wobble weight#a value of 0.0 signifies that the wobble function has no effect; a value of 1.0 signifies that the effect will not be felt when the wobble function's value is zero." },
	FIELD_PAD(4),
	FIELD_PAD(20),
	FIELD_PAD(8),
	FIELD_EXPLANATION("sound", ""),
	{ _field_tag_reference, "sound", &global_sound_reference },
	FIELD_PAD(112),
	FIELD_EXPLANATION("breaking effect", "Controls particle velocities when a damage effect shatters a materal."),
	{ _field_real, "forward velocity:world units per second" },
	{ _field_real, "forward radius:world units" },
	{ _field_real, "forward exponent" },
	FIELD_PAD(12),
	{ _field_real, "outward velocity:world units per second" },
	{ _field_real, "outward radius:world units" },
	{ _field_real, "outward exponent" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("damage", ""),
	{ _field_enum, "side effect", &damage_side_effect_enum },
	{ _field_enum, "category", &damage_category_enum },
	{ _field_long_flags, "flags", &damage_flags },
	{ _field_real, "AOE core radius:world units#if this is area of effect damage" },
	{ _field_real, "damage lower bound" },
	{ _field_real_bounds, "damage upper bound" },
	{ _field_real, "vehicle passthrough penalty:[0,1]#zero damages passengers in vehicles, one does not" },
	{ _field_real, "active camouflage damage:[0,1]#how much more visible this damage makes a player who is active camouflaged" },
	{ _field_real, "stun:[0,1]#amount of stun added to damaged unit" },
	{ _field_real, "maximum stun:[0,1]#damaged unit's stun will never exceed this amount" },
	{ _field_real, "stun time:seconds#duration of stun due to this damage" },
	FIELD_PAD(4),
	{ _field_real, "instantaneous acceleration:[0,+inf]" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_EXPLANATION("damage types", ""),
	FIELD_PAD(152),
	{ _field_string_id, "general_damage" },
	{ _field_string_id, "specific_damage" },
	FIELD_TERMINATOR
};

TAG_GROUP(continuous_damage_effect, CONTINUOUS_DAMAGE_EFFECT_DEFINITION_TAG, 1, sizeof(continuous_damage_effect_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, continuous_damage_effect_definition_postprocess)
{
	{ _field_real_bounds, "radius:world units" },
	{ _field_real_fraction, "cutoff scale:[0,1]" },
	FIELD_PAD(24),
	FIELD_EXPLANATION("Rumble parameters", ""),
	{ _field_real_fraction, "low frequency:[0,1]" },
	{ _field_real_fraction, "high frequency:[0,1]" },
	FIELD_PAD(24),
	FIELD_EXPLANATION("camera shaking", ""),
	{ _field_real, "random translation:world units#random translation in all directions" },
	{ _field_angle, "random rotation:degrees#random rotation in all directions" },
	FIELD_PAD(12),
	{ _field_enum, "wobble function#a function to perturb the effect's behavior over time", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "wobble function period:seconds" },
	{ _field_real_fraction, "wobble weight#a value of 0.0 signifies that the wobble function has no effect; a value of 1.0 signifies that the effect will not be felt when the wobble function's value is zero." },
	FIELD_PAD(4),
	FIELD_PAD(20),
	FIELD_PAD(8),
	FIELD_PAD(160),
	FIELD_EXPLANATION("damage", ""),
	{ _field_enum, "side effect", &damage_side_effect_enum },
	{ _field_enum, "category", &damage_category_enum },
	{ _field_long_flags, "flags", &damage_flags },
	FIELD_PAD(4),
	{ _field_real, "damage lower bound" },
	{ _field_real_bounds, "damage upper bound" },
	{ _field_real, "vehicle passthrough penalty:[0,1]#zero damages passengers in vehicles, one does not" },
	FIELD_PAD(4),
	{ _field_real, "stun:[0,1]#amount of stun added to damaged unit" },
	{ _field_real, "maximum stun:[0,1]#damaged unit's stun will never exceed this amount" },
	{ _field_real, "stun time:seconds#duration of stun due to this damage" },
	FIELD_PAD(4),
	{ _field_real, "instantaneous acceleration:[0,+inf]" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_EXPLANATION("damage modifiers", ""),
	{ _field_real, "dirt:[0,+inf]" },
	{ _field_real, "sand:[0,+inf]" },
	{ _field_real, "stone:[0,+inf]" },
	{ _field_real, "snow:[0,+inf]" },
	{ _field_real, "wood:[0,+inf]" },
	{ _field_real, "metal (hollow):[0,+inf]" },
	{ _field_real, "metal (thin):[0,+inf]" },
	{ _field_real, "metal (thick):[0,+inf]" },
	{ _field_real, "rubber:[0,+inf]" },
	{ _field_real, "glass:[0,+inf]" },
	{ _field_real, "force field:[0,+inf]" },
	{ _field_real, "grunt:[0,+inf]" },
	{ _field_real, "hunter armor:[0,+inf]" },
	{ _field_real, "hunter skin:[0,+inf]" },
	{ _field_real, "elite:[0,+inf]" },
	{ _field_real, "jackal:[0,+inf]" },
	{ _field_real, "jackal energy shield:[0,+inf]" },
	{ _field_real, "engineer:[0,+inf]" },
	{ _field_real, "engineer force field:[0,+inf]" },
	{ _field_real, "flood combat form:[0,+inf]" },
	{ _field_real, "flood carrier form:[0,+inf]" },
	{ _field_real, "cyborg:[0,+inf]" },
	{ _field_real, "cyborg energy shield:[0,+inf]" },
	{ _field_real, "armored human:[0,+inf]" },
	{ _field_real, "human:[0,+inf]" },
	{ _field_real, "sentinel:[0,+inf]" },
	{ _field_real, "monitor:[0,+inf]" },
	{ _field_real, "plastic:[0,+inf]" },
	{ _field_real, "water:[0,+inf]" },
	{ _field_real, "leaves:[0,+inf]" },
	{ _field_real, "elite energy shield:[0,+inf]" },
	{ _field_real, "ice:[0,+inf]" },
	{ _field_real, "hunter shield:[0,+inf]" },
	FIELD_PAD(20),
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

/* ---------- code */

static bool damage_effect_definition_postprocess(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		damage_effect_definition *definition = damage_effect_definition_get(tag_index);

		if (realcmp(definition->camera_shake.periodic_period, 0.0f))
		{
			definition->camera_shake.periodic_period = 1.0f;
		}
		definition->camera_shake.periodic_period *= TICKS_PER_SECOND;

		if (realcmp(definition->screen_flash.max_intensity, 0.0f))
		{
			definition->screen_flash.max_intensity = 1.0f;
		}
	}

	return true;
}

static bool continuous_damage_effect_definition_postprocess(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		continuous_damage_effect_definition *definition = continuous_damage_effect_definition_get(tag_index);

		if (realcmp(definition->camera_shake.periodic_period, 0.0f))
		{
			definition->camera_shake.periodic_period = 1.0f;
		}
		definition->camera_shake.periodic_period *= TICKS_PER_SECOND;
	}

	return true;
}
