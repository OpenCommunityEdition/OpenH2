/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_definitions.h"
#include "ai/ai_scenario_definitions.h"
#include "cache/predicted_resources.h"
#include "game/game_time.h"
#include "interface/weapon_hud_interface_definition.h"
#include "items/equipment_definitions.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\items\\weapon_definitions.cpp"

#define DEFAULT_DAMAGE_PYRAMID_SIZE 0.2f
#define DEFAULT_DAMAGE_PYRAMID_DEPTH 0.8f

enum
{
	MAXIMUM_NUMBER_OF_MAGAZINE_OBJECTS_PER_MAGAZINE = 8,
	MAXIMUM_FIRING_EFFECTS_PER_TRIGGER = 8,
	MAXIMUM_WEAPON_ZOOM_LEVELS = 4
};

/* ---------- macros */

/* what to add every tick to get from 0 to 1 in this time */
#define TIME_TO_RATE(time) ((time) > _real_epsilon ? SECONDS_PER_TICK / (time) : 1.0f)

/* ---------- prototypes */

real weapon_definition_get_damage_potential(long weapon_definition_index, real *rounds_per_second);
static char *format_trigger_definition(long tag_index, tag_block *block, long trigger_index, char *string);
static char *format_magazine(long tag_index, tag_block *block, long magazine_index, char *string);
static bool melee_damage_parameters_postprocess(long tag_index, void *element, bool for_editing);
static bool weapon_postprocess(long tag_index, weapon_definition *weapon, bool for_editing);

/* ---------- globals */

static unsigned long weapon_effect_reference_group_tags[] =
{
	SOUND_DEFINITION_TAG,
	EFFECT_DEFINITION_TAG,
	NONE
};

static tag_reference_definition weapon_effect_reference = { 0, NONE, weapon_effect_reference_group_tags };

TAG_BLOCK(magazine_objects, MAXIMUM_NUMBER_OF_MAGAZINE_OBJECTS_PER_MAGAZINE, sizeof(weapon_ammunition_object), NULL, NULL, NULL)
{
	{ _field_short_integer, "rounds" },
	FIELD_PAD(10),
	{ _field_tag_reference, "equipment^", &global_equipment_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(weapon_magazine_flags, NUMBER_OF_WEAPON_MAGAZINE_FLAGS)
{
	"wastes rounds when reloaded",
	"every round must be chambered"
};

TAG_BLOCK(magazines, MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON, sizeof(weapon_magazine_definition), NULL, format_magazine, NULL)
{
	{ _field_long_flags, "flags", &weapon_magazine_flags },
	{ _field_short_integer, "rounds recharged:per second" },
	{ _field_short_integer, "rounds total initial" },
	{ _field_short_integer, "rounds total maximum" },
	{ _field_short_integer, "rounds loaded maximum" },
	FIELD_PAD(8),
	{ _field_real, "reload time:seconds#the length of time it takes to load a single magazine into the weapon" },
	{ _field_short_integer, "rounds reloaded" },
	FIELD_PAD(2),
	{ _field_real, "chamber time:seconds#the length of time it takes to chamber the next round" },
	FIELD_PAD(8),
	FIELD_PAD(16),
	{ _field_tag_reference, "reloading effect", &weapon_effect_reference },
	{ _field_tag_reference, "chambering effect", &weapon_effect_reference },
	FIELD_PAD(12),
	{ _field_block, "magazines", &magazine_objects },
	FIELD_TERMINATOR
};

TAG_BLOCK(trigger_firing_effect_block, MAXIMUM_FIRING_EFFECTS_PER_TRIGGER, sizeof(trigger_firing_effect), NULL, NULL, NULL)
{
	{ _field_short_integer, "shot count lower bound#the minimum number of times this firing effect will be used, once it has been chosen" },
	{ _field_short_integer, "shot count upper bound#the maximum number of times this firing effect will be used, once it has been chosen" },
	FIELD_PAD(32),
	{ _field_tag_reference, "firing effect^#this effect is used when the weapon is loaded and fired normally", &weapon_effect_reference },
	{ _field_tag_reference, "misfire effect#this effect is used when the weapon is loaded but fired while overheated", &weapon_effect_reference },
	{ _field_tag_reference, "empty effect#this effect is used when the weapon is not loaded", &weapon_effect_reference },
	{ _field_tag_reference, "firing damage#this effect is used when the weapon is loaded and fired normally", &global_damage_reference },
	{ _field_tag_reference, "misfire damage#this effect is used when the weapon is loaded but fired while overheated", &global_damage_reference },
	{ _field_tag_reference, "empty damage#this effect is used when the weapon is not loaded", &global_damage_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(weapon_trigger_flags, NUMBER_OF_WEAPON_TRIGGER_FLAGS)
{
	"tracks fired projectile#poo poo ca ca pee pee",
	"random firing effects#rather than being chosen sequentially, firing effects are picked randomly",
	"can fire with partial ammo#allows a weapon to be fired as long as there is a non-zero amount of ammunition loaded",
	"does not repeat automatically#once fired, this trigger must be released and pressed to fire again",
	"locks in on/off state#once depressed, this trigger must be released and pressed again to turn it off (and likewise to turn it back on)",
	"projectiles use weapon origin#instead of coming out of the magic first person camera origin, the projectiles for this weapon actually come out of the gun",
	"sticks when dropped#if this trigger is pressed when its owner drops the weapon (for whatever reason) this trigger stays down",
	"ejects during chamber#this trigger's ejection port is started during the key frame of its chamber animation",
	"discharging spews",
	"analog rate of fire",
	"use error when unzoomed",
	"projectile vector cannot be adjusted#projectiles fired by this weapon cannot have their direction adjusted by the AI to hit the target",
	"projectiles have identical error"
};

TAG_ENUM(trigger_overcharged_action_enum, NUMBER_OF_TRIGGER_OVERCHARGED_ACTIONS)
{
	"none",
	"explode",
	"discharge"
};

TAG_ENUM(trigger_distribution_function_enum, NUMBER_OF_TRIGGER_DISTRIBUTION_FUNCTIONS)
{
	"point",
	"horizontal fan"
};

TAG_BLOCK(triggers, MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON, sizeof(weapon_trigger_definition), NULL, format_trigger_definition, NULL)
{
	{ _field_long_flags, "flags", &weapon_trigger_flags },
	FIELD_EXPLANATION("firing", ""),
	{ _field_real_bounds, "rounds per second#the number of firing effects created per second" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final rounds per second" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return from its final rounds per second to its initial" },
	{ _field_real_fraction, "blurred rate of fire#a percentage between 0 and 1 which controls how soon in its firing animation the weapon blurs" },
	FIELD_PAD(8),
	{ _field_short_block_index, "magazine#the magazine from which this trigger draws its ammunition", &magazines },
	{ _field_short_integer, "rounds per shot#the number of rounds expended to create a single firing effect" },
	{ _field_short_integer, "minimum rounds loaded#the minimum number of rounds necessary to fire the weapon" },
	{ _field_short_integer, "rounds between tracers#the number of non-tracer rounds fired between tracers" },
	FIELD_PAD(6),
	{ _field_enum, "firing noise#how loud this weapon appears to the AI", &ai_sound_volume_enum },
	FIELD_EXPLANATION("error", ""),
	{ _field_real_bounds, "error#the accuracy (between 0.0 and 1.0) of the weapon during firing" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final error" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial error" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("charging", ""),
	{ _field_real, "charging time:seconds#the amount of time it takes for this trigger to become fully charged" },
	{ _field_real, "charged time:seconds#the amount of time this trigger can be charged before becoming overcharged" },
	{ _field_enum, "overcharged action", &trigger_overcharged_action_enum },
	FIELD_PAD(2),
	{ _field_real, "charged illumination:[0,1]#the amount of illumination given off when the weapon is fully charged" },
	{ _field_real, "spew time:seconds#length of time the weapon will spew (fire continuously) while discharging" },
	{ _field_tag_reference, "charging effect#the charging effect is created once when the trigger begins to charge", &weapon_effect_reference },
	FIELD_EXPLANATION("projectile", ""),
	{ _field_enum, "distribution function", &trigger_distribution_function_enum },
	{ _field_short_integer, "projectiles per shot" },
	{ _field_real, "distribution angle:degrees" },
	FIELD_PAD(4),
	{ _field_angle, "minimum error:degrees" },
	{ _field_angle_bounds, "error angle:degrees" },
	{ _field_real_point3d, "first person offset:world units#+x is forward, +z is up, +y is left" },
	FIELD_PAD(4),
	{ _field_tag_reference, "projectile", &global_projectile_reference },
	FIELD_EXPLANATION("misc", ""),
	{ _field_real, "ejection port recovery time#the amount of time (in seconds) it takes for the ejection port to transition from 1.0 (open) to 0.0 (closed) after a shot has been fired" },
	{ _field_real, "illumination recovery time#the amount of time (in seconds) it takes the illumination function to transition from 1.0 (bright) to 0.0 (dark) after a shot has been fired" },
	FIELD_PAD(12),
	{ _field_real_fraction, "heat generated per round:[0,1]#the amount of heat generated each time the trigger is fired" },
	{ _field_real_fraction, "age generated per round:[0,1]#the amount the weapon ages each time the trigger is fired" },
	FIELD_PAD(4),
	{ _field_real, "overload time:seconds#the next trigger fires this often while holding down this trigger" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("angle change (recoil)", ""),
	{ _field_angle_bounds, "angle change per shot#angle change per shot of the weapon during firing" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final angle change per shot" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial angle change per shot" },
	{ _field_enum, "angle change per shot function#how fast the angle changes", &global_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_PAD(12),
	FIELD_PAD(24),
	{ _field_block, "firing effects#firing effects determine what happens when this trigger is fired", &trigger_firing_effect_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(weapon_flags, NUMBER_OF_WEAPON_DEFINITION_FLAGS)
{
	"vertical heat display",
	"mutually exclusive triggers",
	"attacks automatically on bump",
	"must be readied",
	"doesn't count toward maximum",
	"aim assists only when zoomed",
	"prevents grenade throwing",
	"must be picked up",
	"holds triggers when dropped",
	"prevents melee attack",
	"detonates when dropped",
	"cannot fire at maximum age",
	"secondary trigger overrides grenades",
	"(OBSOLETE)does not depower active camo in multilplayer",
	"enables integrated night vision",
	"AIs use weapon melee damage"
};

TAG_ENUM(weapon_function_mode_enum, NUMBER_OF_WEAPON_FUNCTION_MODES)
{
	"none",
	"heat",
	"primary ammunition",
	"secondary ammunition",
	"primary rate of fire",
	"secondary rate of fire",
	"ready",
	"primary ejection port",
	"secondary ejection port",
	"overheated",
	"primary charged",
	"secondary charged",
	"illumination",
	"age",
	"integrated light",
	"primary firing",
	"secondary firing",
	"primary trigger down",
	"secondary trigger down"
};

TAG_ENUM(weapon_secondary_trigger_mode_enum, NUMBER_OF_WEAPON_SECONDARY_TRIGGER_MODES)
{
	"normal",
	"slaved to primary",
	"inhibits primary",
	"loads alterate ammunition",
	"loads multiple primary ammunition"
};

TAG_ENUM(weapon_movement_penalty_mode_enum, NUMBER_OF_WEAPON_MOVEMENT_PENALTY_MODES)
{
	"always",
	"when zoomed",
	"when zoomed or reloading"
};

TAG_ENUM(weapon_type_enum, NUMBER_OF_WEAPON_TYPES)
{
	"undefined",
	"shotgun",
	"needler",
	"plasma pistol",
	"plasma rifle"
};

static TAG_REFERENCE_DEFINITION(weapon_first_person_animations_reference, MODEL_ANIMATION_GRAPH_TAG);

static TAG_REFERENCE_DEFINITION(weapon_first_person_model_reference, RENDER_MODEL_DEFINITION_TAG);

TAG_STRUCT(aim_assist_struct, 'easd', "", sizeof(aim_assist_parameters))
{
	{ _field_angle, "autoaim angle:degrees#the maximum angle that autoaim works at full strength" },
	{ _field_real, "autoaim range:world units#the maximum distance that autoaim works at full strength" },
	{ _field_angle, "magnetism angle:degrees#the maximum angle that magnetism works at full strength" },
	{ _field_real, "magnetism range:world units#the maximum distance that magnetism works at full strength" },
	{ _field_angle, "deviation angle:degrees#the maximum angle that a projectile is allowed to deviate from the gun barrel" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

tag_field melee_aim_assist_fields_v1[] =
{
	FIELD_TERMINATOR
};

tag_field melee_aim_assist_fields_v2[] =
{
	{ _field_angle, "magnetism angle:degrees#the maximum angle that magnetism works at full strength" },
	{ _field_real, "magnetism range:world units#the maximum distance that magnetism works at full strength" },
	FIELD_PAD(8),
	{ _field_real, "throttle magnitude" },
	{ _field_real, "throttle minimum distance" },
	{ _field_angle, "throttle maximum adjustment angle:degrees" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field_set melee_aim_assist_struct_field_sets[] =
{
	TAG_FIELD_SET(melee_aim_assist_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(melee_aim_assist_fields_v2, 0, NULL, sizeof(s_melee_aim_assist_parameters))
};

static TAG_BLOCK_WITH_FIELD_SETS(melee_aim_assist_struct_block, "melee_aim_assist_struct", 1, melee_aim_assist_struct_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition melee_aim_assist_struct = { "melee_aim_assist_struct", 'masd', "", &melee_aim_assist_struct_block };

tag_field melee_damage_parameters_fields_v1[] =
{
	FIELD_TERMINATOR
};

tag_field melee_damage_parameters_fields_v2[] =
{
	{ _field_real_euler_angles2d, "damage pyramid angles" },
	{ _field_real, "damage pyramid depth" },
	FIELD_EXPLANATION("melee combo damage", ""),
	{ _field_tag_reference, "1st hit melee damage", &global_damage_reference },
	{ _field_tag_reference, "1st hit melee response", &global_damage_reference },
	{ _field_tag_reference, "2nd hit melee damage", &global_damage_reference },
	{ _field_tag_reference, "2nd hit melee response", &global_damage_reference },
	{ _field_tag_reference, "3rd hit melee damage", &global_damage_reference },
	{ _field_tag_reference, "3rd hit melee response", &global_damage_reference },
	FIELD_TERMINATOR
};

static tag_field_set melee_damage_parameters_struct_field_sets[] =
{
	TAG_FIELD_SET(melee_damage_parameters_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(melee_damage_parameters_fields_v2, 0, NULL, sizeof(s_melee_damage_parameters))
};

static TAG_BLOCK_WITH_FIELD_SETS(melee_damage_parameters_struct_block, "melee_damage_parameters_struct", 1, melee_damage_parameters_struct_field_sets, melee_damage_parameters_postprocess, NULL, NULL, NULL);

static tag_struct_definition melee_damage_parameters_struct = { "melee_damage_parameters_struct", 'mdps', "", &melee_damage_parameters_struct_block };

TAG_GROUP_FULL(weapon, WEAPON_DEFINITION_TAG, 2, sizeof(_weapon_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), ITEM_DEFINITION_TAG, NULL, weapon_postprocess, NULL, NULL, NULL)
{
	FIELD_EXPLANATION("$$$ WEAPON $$$", 
		"All weapons should have 'primary trigger' and 'secondary trigger' markers as appropriate.\n"
		"Blurred permutations are called '$primary-blur' and '$secondary-blur'."),
	{ _field_long_flags, "flags", &weapon_flags },
	{ _field_old_string_id, "label#the string used to match this weapon to an animation mode in the unit carrying it" },
	{ _field_enum, "secondary trigger mode", &weapon_secondary_trigger_mode_enum },
	{ _field_short_integer, "maximum alternate shots loaded#if the second trigger loads alternate ammunition, this is the maximum number of shots that can be loaded at a time" },
	FIELD_EXPLANATION("export to functions", ""),
	{ _field_enum, "A in", &weapon_function_mode_enum },
	{ _field_enum, "B in", &weapon_function_mode_enum },
	{ _field_enum, "C in", &weapon_function_mode_enum },
	{ _field_enum, "D in", &weapon_function_mode_enum },
	{ _field_real, "ready time:seconds" },
	{ _field_tag_reference, "ready effect", &weapon_effect_reference },
	FIELD_EXPLANATION("heat", ""),
	{ _field_real_fraction, "heat recovery threshold:[0,1]#the heat value a weapon must return to before leaving the overheated state, once it has become overheated in the first place" },
	{ _field_real_fraction, "overheated threshold:[0,1]#the heat value over which a weapon first becomes overheated (should be greater than the heat recovery threshold)" },
	{ _field_real_fraction, "heat detonation threshold:[0,1]#the heat value above which the weapon has a chance of exploding each time it is fired" },
	{ _field_real_fraction, "heat detonation fraction:[0,1]#the percent chance (between 0.0 and 1.0) the weapon will explode when fired over the heat detonation threshold" },
	{ _field_real_fraction, "heat loss per second:[0,1]#the amount of heat lost each second when the weapon is not being fired" },
	{ _field_real_fraction, "heat illumination:[0,1]#the amount of illumination given off when the weapon is overheated" },
	{ _field_real_fraction, "overheated heat loss per second:[0,1]#the amount of heat lost each second when the weapon is not being fired" },
	FIELD_PAD(12),
	{ _field_tag_reference, "overheated", &weapon_effect_reference },
	{ _field_tag_reference, "detonation", &weapon_effect_reference },
	{ _field_tag_reference, "player melee damage", &global_damage_reference },
	{ _field_tag_reference, "player melee response", &global_damage_reference },
	FIELD_EXPLANATION("melee aim assist", 
		"magnetism angle: the maximum angle that magnetism works at full strength\n"
		"magnetism range: the maximum distance that magnetism works at full strength\n"
		"throttle magnitude: additional throttle to apply towards target when melee-ing w/ magnetism\n"
		"throttle minimum distance: minimum distance to target that throttle magnetism kicks in\n"
		"throttle maximum adjustment angle: maximum angle throttle magnetism will have an effect, relative to the players movement throttle\n"),
	{ _field_struct, "melee aim assist", &melee_aim_assist_struct },
	FIELD_EXPLANATION("melee damage parameters", 
		"damage pyramid angles: defines the frustum from the camera that the melee-attack uses to find targets\n"
		"damage pyramid depth: how far the melee attack searches for a target"),
	{ _field_struct, "melee damage parameters", &melee_damage_parameters_struct },
	FIELD_PAD(8),
	FIELD_EXPLANATION("actor firing parameters", "an optional actor variant that specifies the burst geometry and firing patterns to be used with this weapon"),
	{ _field_tag_reference, "actor firing parameters", &global_actor_variant_reference },
	FIELD_EXPLANATION("reticle", ""),
	{ _field_real, "near reticle range:world units#the range at which the closer of the two static target reticles will be drawn" },
	{ _field_real, "far reticle range:world units#the range at which the farther of the two static target reticles will be drawn" },
	{ _field_real, "intersection reticle range#the maximum range at which the dynamic target reticle will be drawn" },
	FIELD_PAD(2),
	FIELD_EXPLANATION("zoom", ""),
	{ _field_short_integer, "magnification levels#the number of magnification levels this weapon allows" },
	{ _field_real_bounds, "magnification range" },
	FIELD_EXPLANATION("weapon aim assist", ""),
	{ _field_struct, "weapon aim assist", &aim_assist_struct },
	FIELD_EXPLANATION("movement", ""),
	{ _field_enum, "movement penalized", &weapon_movement_penalty_mode_enum },
	FIELD_PAD(2),
	{ _field_real_fraction, "forward movement penalty#percent slowdown to forward movement for units carrying this weapon" },
	{ _field_real_fraction, "sideways movement penalty#percent slowdown to sideways and backward movement for units carrying this weapon" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("AI targeting parameters", ""),
	{ _field_real, "minimum target range#minimum range that actors using this weapon will try and target stuff at" },
	{ _field_real, "looking time modifier#how much faster actors look around idly using this weapon (zero is unchanged)" },
	{ _field_real, "AI scariness" },
	FIELD_EXPLANATION("miscellaneous", ""),
	{ _field_real, "light power-on time:seconds" },
	{ _field_real, "light power-off time:seconds" },
	{ _field_tag_reference, "light power-on effect", &weapon_effect_reference },
	{ _field_tag_reference, "light power-off effect", &weapon_effect_reference },
	{ _field_real, "age heat recovery penalty#how much the weapon's heat recovery is penalized as it ages" },
	{ _field_real, "age rate of fire penalty#how much the weapon's rate of fire is penalized as it ages" },
	{ _field_real_fraction, "age misfire start:[0,1]#the age threshold when the weapon begins to misfire" },
	{ _field_real_fraction, "age misfire chance:[0,1]#at age 1.0, the misfire chance per shot" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("interface", ""),
	{ _field_tag_reference, "first person model", &weapon_first_person_model_reference },
	{ _field_tag_reference, "first person animations", &weapon_first_person_animations_reference },
	FIELD_PAD(4),
	{ _field_tag_reference, "hud interface", &global_weapon_hud_interface_reference },
	{ _field_tag_reference, "pickup sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-in sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-out sound", &global_sound_reference },
	FIELD_PAD(12),
	{ _field_real, "active camo ding#how much to decrease active camo when a round is fired" },
	{ _field_real, "active camo regrowth rate#how fast to increase active camo (per tick) when a round is fired" },
	FIELD_PAD(12),
	FIELD_PAD(2),
	FIELD_EXPLANATION("more miscellaneous", ""),
	{ _field_enum, "weapon type", &weapon_type_enum },
	{ _field_block, "predicted resources", &predicted_resource_block },
	{ _field_block, "magazines", &magazines },
	{ _field_block, "triggers", &triggers },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_weapon_reference, WEAPON_DEFINITION_TAG);

/* ---------- public code */

real weapon_definition_get_damage_potential(long weapon_definition_index, real *rounds_per_second)
{
	weapon_definition const *weapon_definition = weapon_definition_get(weapon_definition_index);
	weapon_trigger_definition const *trigger_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.triggers, 0, weapon_trigger_definition);
	real damage_potential = 0.0f;

	if (rounds_per_second)
	{
		*rounds_per_second = trigger_definition->final_rate_of_fire;
	}

	if (trigger_definition->projectile.index != NONE)
	{
		projectile_definition const *projectile_definition = projectile_definition_get(trigger_definition->projectile.index);

		if (projectile_definition->projectile.impact_damage.index != NONE)
		{
			damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(projectile_definition->projectile.impact_damage.index);

			damage_potential += (damage_effect_definition->damage.damage_lower_bound + damage_effect_definition->damage.damage_upper_bound) / 2.0f;
		}

		if (projectile_definition->projectile.detonation_damage.index != NONE)
		{
			damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(projectile_definition->projectile.detonation_damage.index);

			damage_potential += (damage_effect_definition->damage.damage_lower_bound + damage_effect_definition->damage.damage_upper_bound) / 2.0f;
		}
	}

	return damage_potential;
}

/* ---------- private code */

static char *format_trigger_definition(long tag_index, tag_block *block, long trigger_index, char *string)
{
	static char const *trigger_names[MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON] =
	{
		"primary",
		"secondary"
	};

	match_assert(THIS_FILE, 638, trigger_index>=0 && trigger_index<MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON);

	return strcpy(string, trigger_names[trigger_index]);
}

static char *format_magazine(long tag_index, tag_block *block, long magazine_index, char *string)
{
	static char const *magazine_names[MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON] =
	{
		"primary",
		"secondary"
	};

	match_assert(THIS_FILE, 655, magazine_index>=0 && magazine_index<MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON);

	return strcpy(string, magazine_names[magazine_index]);
}

/* makes half the width and the height of the pyramid's far end from its angles */
static bool melee_damage_parameters_postprocess(long tag_index, void *element, bool for_editing)
{
	s_melee_damage_parameters *parameters = (s_melee_damage_parameters *)element;

	if (!for_editing)
	{
		if (parameters->damage_pyramid_depth <= 0.0f)
		{
			parameters->damage_pyramid_depth = DEFAULT_DAMAGE_PYRAMID_DEPTH;
		}

		if (parameters->damage_pyramid_angles.yaw <= 0.0f)
		{
			parameters->damage_pyramid_angles.yaw = arctangent(DEFAULT_DAMAGE_PYRAMID_SIZE, DEFAULT_DAMAGE_PYRAMID_DEPTH);
		}
		parameters->damage_pyramid_angles.yaw = tangent(parameters->damage_pyramid_angles.yaw) * parameters->damage_pyramid_depth;

		if (parameters->damage_pyramid_angles.pitch <= 0.0f)
		{
			parameters->damage_pyramid_angles.pitch = arctangent(DEFAULT_DAMAGE_PYRAMID_SIZE, DEFAULT_DAMAGE_PYRAMID_DEPTH);
		}
		parameters->damage_pyramid_angles.pitch = tangent(parameters->damage_pyramid_angles.pitch) * parameters->damage_pyramid_depth;
	}

	return true;
}

static bool weapon_postprocess(long tag_index, weapon_definition *weapon, bool for_editing)
{
	if (!for_editing)
	{
		short magazine_index;
		short trigger_index;

		for (magazine_index = 0; magazine_index < weapon->weapon.magazines.count; magazine_index++)
		{
			weapon_magazine_definition *magazine = TAG_BLOCK_GET_ELEMENT(&weapon->weapon.magazines, magazine_index, weapon_magazine_definition);

			if (magazine->rounds_reloaded < 0)
			{
				magazine->rounds_reloaded = magazine->rounds_loaded_maximum;
			}
		}

		for (trigger_index = 0; trigger_index < weapon->weapon.triggers.count; trigger_index++)
		{
			weapon_trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&weapon->weapon.triggers, trigger_index, weapon_trigger_definition);

			if (trigger->magazine_index < 0 || trigger->magazine_index >= weapon->weapon.magazines.count)
			{
				trigger->magazine_index = NONE;
			}

			if (trigger->projectiles_per_shot == 0)
			{
				trigger->projectiles_per_shot = 1;
			}

			trigger->runtime_ejection_port_recovery_time = TIME_TO_RATE(trigger->ejection_port_recovery_time);
			trigger->runtime_illumination_recovery_time = TIME_TO_RATE(trigger->illumination_recovery_time);
			trigger->runtime_rate_of_fire_acceleration_time = TIME_TO_RATE(trigger->rate_of_fire_acceleration_time);
			trigger->runtime_rate_of_fire_deceleration_time = TIME_TO_RATE(trigger->rate_of_fire_deceleration_time);
			trigger->runtime_error_acceleration_time = TIME_TO_RATE(trigger->error_acceleration_time);
			trigger->runtime_error_deceleration_time = TIME_TO_RATE(trigger->error_deceleration_time);
			trigger->runtime_angle_change_acceleration_rate = TIME_TO_RATE(trigger->angle_change_acceleration_rate);
			/* an original bug: the acceleration once more */
			trigger->runtime_angle_change_deceleration_rate = trigger->angle_change_deceleration_rate > _real_epsilon
				? SECONDS_PER_TICK / trigger->angle_change_acceleration_rate
				: 1.0f;
		}

		weapon->weapon.zoom_level_count = PIN(weapon->weapon.zoom_level_count, 0, MAXIMUM_WEAPON_ZOOM_LEVELS);
	}

	return true;
}
