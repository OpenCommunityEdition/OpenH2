/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/character_definitions.h"
#include "ai/styles.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "items/equipment_definitions.h"
#include "items/weapons.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#ifdef TAG_BUILD

/* ---------- prototypes */

extern enum_definition actor_type_enum;

static char *format_attitude_properties_block(long tag_index, tag_block *block, long element_index, char *string);
static bool character_vitality_properties_postprocess(long tag_index, character_vitality_properties *properties, bool for_editing);
static bool character_perception_properties_postprocess(long tag_index, character_perception_properties *properties, bool for_editing);
static bool character_look_properties_postprocess(long tag_index, character_look_properties *properties, bool for_editing);
static bool character_evasion_properties_postprocess(long tag_index, character_evasion_properties *properties, bool for_editing);
static bool grenade_properties_postprocess(long tag_index, character_grenade_properties *properties, bool for_editing);

/* ---------- globals */

/* ---------- tag definitions */

TAG_FLAGS(character_unused_flags, 1)
{
	"Flag1"
};

TAG_FLAGS(character_general_flags, k_character_general_flags_count)
{
	"swarm",
	"flying"
};

TAG_BLOCK(character_general_block, 1, sizeof(character_general_properties), NULL, NULL, NULL)
{
	{ _field_long_flags, "general flags", &character_general_flags },
	{ _field_enum, "type", &actor_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(100),
	{ _field_real, "scariness#the inherent scariness of the character" },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_vitality_flags, 1)
{
	"unused"
};

TAG_BLOCK(character_vitality_block, 1, sizeof(character_vitality_properties), character_vitality_properties_postprocess, NULL, NULL)
{
	{ _field_long_flags, "vitality flags", &character_vitality_flags },
	{ _field_real, "body vitality#maximum body vitality of our unit" },
	{ _field_real, "shield vitality#maximum shield vitality of our unit" },
	FIELD_PAD(12),
	{ _field_real, "soft ping threshold (with shields)#damage necessary to trigger a soft ping when shields are up" },
	{ _field_real, "soft ping threshold (no shields)#damage necessary to trigger a soft ping when shields are down" },
	{ _field_real, "soft ping min interrupt time#minimum time before a soft ping can be interrupted" },
	FIELD_PAD(4),
	{ _field_real, "hard ping threshold (with shields)#damage necessary to trigger a hard ping when shields are up" },
	{ _field_real, "hard ping threshold (no shields)#damage necessary to trigger a hard ping when shields are down" },
	{ _field_real, "hard ping min interrupt time#minimum time before a hard ping can be interrupted" },
	FIELD_PAD(4),
	{ _field_real, "current damage decay delay#current damage begins to fall after a time delay has passed since last the damage" },
	{ _field_real, "current damage decay time#amount of time it would take for 100% current damage to decay to 0" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	{ _field_real, "recent damage decay delay#recent damage begins to fall after a time delay has passed since last the damage" },
	{ _field_real, "recent damage decay time#amount of time it would take for 100% recent damage to decay to 0" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	{ _field_real, "shield recharge delay time#amount of time delay before a shield begins to recharge" },
	{ _field_real, "shield recharge time#amount of time for shields to recharge completely" },
	{ _field_real, "stun threshold#stun level that triggers the stunned state (currently, the 'stunned' behavior)" },
	{ _field_real_bounds, "stun time bounds:seconds" },
	FIELD_TERMINATOR
};

/* the block has the unused flags instead */
TAG_FLAGS(character_perception_flags, k_character_perception_flags_count)
{
	"character can see in darkness"
};

TAG_BLOCK(character_perception_block, 1, sizeof(character_perception_properties), character_perception_properties_postprocess, NULL, NULL)
{
	{ _field_long_flags, "perception flags", &character_unused_flags },
	{ _field_real, "max vision distance:world units#maximum range of sight" },
	{ _field_angle, "central vision angle:degrees#horizontal angle within which we see targets out to our maximum range" },
	{ _field_angle, "max vision angle:degrees#maximum horizontal angle within which we see targets at range" },
	FIELD_PAD(4),
	{ _field_angle, "peripheral vision angle:degrees#maximum horizontal angle within which we can see targets out of the corner of our eye" },
	{ _field_real, "peripheral distance:world units#maximum range at which we can see targets our of the corner of our eye" },
	FIELD_PAD(4),
	FIELD_PAD(24),
	{ _field_real, "hearing distance:world units#maximum range at which sounds can be heard" },
	{ _field_real, "notice projectile chance:[0,1]#random chance of noticing a dangerous enemy projectile (e.g. grenade)" },
	{ _field_real, "notice vehicle chance:[0,1]#random chance of noticing a dangerous vehicle" },
	FIELD_PAD(8),
	{ _field_real, "combat perception time:seconds#time required to acknowledge a visible enemy when we are already in combat or searching for them" },
	{ _field_real, "guard perception time:seconds#time required to acknowledge a visible enemy when we have been alerted" },
	{ _field_real, "non-combat perception time:seconds#time required to acknowledge a visible enemy when we are not alerted" },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_BLOCK(character_look_block, 1, sizeof(character_look_properties), character_look_properties_postprocess, NULL, NULL)
{
	{ _field_real_euler_angles2d, "maximum aiming deviation:degrees#how far we can turn our weapon" },
	{ _field_real_euler_angles2d, "maximum looking deviation:degrees#how far we can turn our head" },
	FIELD_PAD(16),
	{ _field_angle, "noncombat look delta L:degrees#how far we can turn our head left away from our aiming vector when not in combat" },
	{ _field_angle, "noncombat look delta R:degrees#how far we can turn our head right away from our aiming vector when not in combat" },
	{ _field_angle, "combat look delta L:degrees#how far we can turn our head left away from our aiming vector when in combat" },
	{ _field_angle, "combat look delta R:degrees#how far we can turn our head right away from our aiming vector when in combat" },
	{ _field_real_bounds, "noncombat idle looking:seconds#rate at which we change look around randomly when not in combat" },
	{ _field_real_bounds, "noncombat idle aiming:seconds#rate at which we change aiming directions when looking around randomly when not in combat" },
	{ _field_real_bounds, "combat idle looking:seconds#rate at which we change look around randomly when searching or in combat" },
	{ _field_real_bounds, "combat idle aiming:seconds#rate at which we change aiming directions when looking around randomly when searching or in combat" },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_movement_flags, k_character_movement_flags_count)
{
	"danger crouch allow movement"
};

TAG_BLOCK(character_movement_block, 1, sizeof(character_movement_properties), NULL, NULL, NULL)
{
	{ _field_long_flags, "movement flags", &character_movement_flags },
	{ _field_real, "pathfinding radius" },
	FIELD_PAD(24),
	{ _field_real, "dive grenade chance" },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_engage_block, k_style_attitude_count, sizeof(character_engage_properties), NULL, format_attitude_properties_block, NULL)
{
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_real, "Crouch danger threshold#When danger rises above the threshold, the actor crouches" },
	{ _field_real, "Stand danger threshold#When danger drops below this threshold, the actor can stand again." },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_evasion_block, k_style_attitude_count, sizeof(character_evasion_properties), character_evasion_properties_postprocess, format_attitude_properties_block, NULL)
{
	FIELD_PAD(4),
	{ _field_real, "Evasion danger threshold#Consider evading when immediate danger surpasses threshold" },
	{ _field_real, "Evasion delay timer#Wait at least this delay between evasions" },
	{ _field_real, "Evasion chance#If danger is above threshold, the chance that we will evade. Expressed as chance of evading within a 1 second time period" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK(character_cover_block, k_style_attitude_count, sizeof(character_cover_properties), NULL, format_attitude_properties_block, NULL)
{
	{ _field_long_flags, "cover flags", &character_unused_flags },
	{ _field_real_bounds, "hide behind cover time:seconds#how long we stay behind cover after seeking cover" },
	FIELD_PAD(4),
	{ _field_real, "Cover vitality threshold#When vitality drops below this level, possibly trigger a cover" },
	{ _field_real, "Cover shield fraction#trigger cover when shield drops below this fraction (low shield cover impulse must be enabled)" },
	{ _field_real, "Cover check delay#amount of time I will wait before trying again after covering" },
	{ _field_real, "Emerge from cover when shield fraction reaches threshold#Emerge from cover when shield fraction reaches threshold" },
	{ _field_real, "Cover danger threshold#Danger must be this high to cover. At a danger level of 'danger threshold', the chance of seeking cover is the cover chance lower bound (below)" },
	{ _field_real, "Danger upper threshold#At or above danger level of upper threshold, the chance of seeking cover is the cover chance upper bound (below)" },
	FIELD_EXPLANATION("Cover chance", 
		"The Bounds on the chance of seeking cover.\n"
		"The lower bound is valid when the danger is at 'danger threshold'\n"
		"The upper bound is valid when the danger is at or above 'danger upper threshold'.\n"
		"It is interpolated linearly everywhere in between.\n"
		" All chances are expressed as 'chance of triggering cover in a 1 second period'."),
	{ _field_real_bounds, "Cover chance#Bounds on the chances of seeking cover." },
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

TAG_FLAGS(character_search_flags, 1)
{
	"Flag1"
};

TAG_BLOCK(character_search_block, k_style_attitude_count, sizeof(character_search_properties), NULL, format_attitude_properties_block, NULL)
{
	{ _field_long_flags, "Search flags", &character_search_flags },
	FIELD_PAD(24),
	{ _field_real_bounds, "search time" },
	FIELD_PAD(24),
	FIELD_EXPLANATION("Uncover", ""),
	{ _field_real_bounds, "Uncover distance bounds#Distance of uncover point from target. Hard lower limit, soft upper limit." },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_presearch_block, k_style_attitude_count, sizeof(character_presearch_properties), NULL, format_attitude_properties_block, NULL)
{
	{ _field_long_flags, "Pre-search flags", &character_unused_flags },
	FIELD_PAD(24),
	{ _field_real_bounds, "Min/Max pre-search bounds#If the min presearch time expires and the target is (actually) outside the min-certainty radius, presearch turns off" },
	{ _field_real, "Min certainty radius" },
	{ _field_real, "Max uncover distance" },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(character_weapon_reference, WEAPON_DEFINITION_TAG);

TAG_ENUM(character_special_fire_mode_enum, NUMBER_OF_ACTOR_SPECIAL_FIRE_MODES)
{
	"none",
	"overcharge",
	"secondary trigger"
};

TAG_ENUM(character_special_fire_situation_enum, NUMBER_OF_ACTOR_SPECIAL_FIRE_SITUATIONS)
{
	"never",
	"enemy visible",
	"enemy out of sight",
	"strafing"
};

TAG_BLOCK(character_weapons_block, 100, sizeof(character_weapon_properties), NULL, NULL, NULL)
{
	{ _field_long_flags, "weapons flags", &character_unused_flags },
	{ _field_tag_reference, "weapon^", &character_weapon_reference },
	{ _field_real, "maximum firing distance:world units#we can only fire our weapon at targets within this distance" },
	{ _field_real, "rate of fire#how many times per second we pull the trigger (zero = continuously held down)" },
	{ _field_angle, "projectile error:degrees#error added to every projectile we fire" },
	{ _field_real_bounds, "first burst delay time:seconds" },
	{ _field_real, "surprise delay time:seconds" },
	{ _field_real, "surprise fire-wildly time:seconds" },
	{ _field_real, "death fire-wildly chance:[0,1]" },
	{ _field_real, "death fire-wildly time:seconds" },
	{ _field_real_bounds, "desired combat range:world units" },
	{ _field_real_vector3d, "custom stand gun offset#custom standing gun offset for overriding the default in the base actor" },
	{ _field_real_vector3d, "custom crouch gun offset#custom crouching gun offset for overriding the default in the base actor" },
	{ _field_real, "target tracking:[0,1]#how well our bursts track moving targets. 0.0= fire at the position they were standing when we started the burst. 1.0= fire at current position" },
	{ _field_real, "target leading:[0,1]#how much we lead moving targets. 0.0= no prediction. 1.0= predict completely." },
	{ _field_real, "weapon damage modifier#what fraction of its normal damage our weapon inflicts (zero = no modifier)" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("burst geometry", 
		"at the start of every burst we pick a random point near the target to fire at, on either the left or the right side.\n"
		"the burst origin angle controls whether this error is exactly horizontal or might have some vertical component.\n"
		"\n"
		"over the course of the burst we move our projectiles back in the opposite direction towards the target. this return motion is also controlled by an angle that specifies how close to the horizontal it is.\n"
		"\n"
		"for example if the burst origin angle and the burst return angle were both zero, and the return length was the same as the burst length, every burst would start the same amount away from the target (on either the left or right) and move back to exactly over the target at the end of the burst."),
	{ _field_real, "burst origin radius:world units#how far away from the target the starting point is" },
	{ _field_angle, "burst origin angle:degrees#the range from the horizontal that our starting error can be" },
	{ _field_real_bounds, "burst return length:world units#how far the burst point moves back towards the target (could be negative)" },
	{ _field_angle, "burst return angle:degrees#the range from the horizontal that the return direction can be" },
	{ _field_real_bounds, "burst duration:seconds#how long each burst we fire is" },
	{ _field_real_bounds, "burst separation:seconds#how long we wait between bursts" },
	{ _field_angle, "burst angular velocity:degrees per second#the maximum rate at which we can sweep our fire (zero = unlimited)" },
	FIELD_PAD(4),
	{ _field_real, "special damage modifier:[0,1]#damage modifier for special weapon fire (applied in addition to the normal damage modifier. zero = no change)" },
	{ _field_angle, "special projectile error:degrees#projectile error angle for special weapon fire (applied in addition to the normal error)" },
	FIELD_EXPLANATION("special-case firing properties", ""),
	{ _field_real, "super-ballistic range#we try to aim our shots super-ballistically if target is outside this range (zero = never)" },
	{ _field_real, "bombardment range#we offset our burst targets randomly by this range when firing at non-visible enemies (zero = never)" },
	{ _field_enum, "special-fire mode#the type of special weapon fire that we can use", &character_special_fire_mode_enum },
	{ _field_enum, "special-fire situation#when we will decide to use our special weapon fire mode", &character_special_fire_situation_enum },
	{ _field_real, "special-fire chance:[0,1]#how likely we are to use our special weapon fire mode" },
	{ _field_real, "special-fire delay:seconds#how long we must wait between uses of our special weapon fire mode" },
	FIELD_PAD(24),
	FIELD_EXPLANATION("Weapon drop when killed", ""),
	{ _field_real_bounds, "drop weapon loaded#amount of ammo loaded into the weapon that we drop (in fractions of a clip, e.g. 0.3 to 0.5)" },
	{ _field_short_integer_bounds, "drop weapon ammo#total number of rounds in the weapon that we drop (ignored for energy weapons)" },
	FIELD_TERMINATOR
};

extern char const *global_ai_grenade_type_enum_strings[];
enum_definition global_ai_grenade_type_enum = { NUMBER_OF_UNIT_GRENADE_TYPES + 1, global_ai_grenade_type_enum_strings };
static char const *global_ai_grenade_type_enum_strings[] =
{
	"NONE",
	"Human grenade",
	"Covenant Plasma"
};

TAG_ENUM(character_grenade_trajectory_type_enum, 3)
{
	"toss",
	"lob",
	"bounce"
};

/* a member of actor variants, padding here */
TAG_ENUM(character_grenade_stimulus_type_enum, NUMBER_OF_CHARACTER_GRENADE_STIMULUS_TYPES)
{
	"never",
	"visible target",
	"seek cover"
};

TAG_BLOCK(character_grenades_block, 10, sizeof(character_grenade_properties), grenade_properties_postprocess, NULL, NULL)
{
	{ _field_long_flags, "grenades flags", &character_unused_flags },
	{ _field_enum, "grenade type#type of grenades that we throw^", &global_grenade_type_enum },
	{ _field_enum, "trajectory type#how we throw our grenades", &character_grenade_trajectory_type_enum },
	FIELD_PAD(2),
	{ _field_short_integer, "minimum enemy count#how many enemies must be within the radius of the grenade before we will consider throwing there" },
	{ _field_real, "enemy radius:world units#we consider enemies within this radius when determining where to throw" },
	FIELD_PAD(4),
	{ _field_real, "grenade velocity:world units per second#how fast we can throw our grenades" },
	{ _field_real_bounds, "grenade ranges:world units#ranges within which we will consider throwing a grenade" },
	{ _field_real, "collateral damage radius:world units#we won't throw if there are friendlies around our target within this range" },
	{ _field_real_fraction, "grenade chance:[0,1]#how likely we are to throw a grenade" },
	{ _field_real, "grenade check time:seconds#for continuous stimuli (e.g. visible target), how often we check to see if we want to throw a grenade" },
	FIELD_PAD(20),
	FIELD_EXPLANATION("Grenade drop when killed", ""),
	{ _field_short_integer_bounds, "grenade count#number of grenades that we start with" },
	{ _field_real, "dont drop grenades chance:[0,1]#how likely we are not to drop any grenades when we die, even if we still have some" },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_flags, 1)
{
	"Flag1"
};

static TAG_REFERENCE_DEFINITION(character_parent_character_reference, CHARACTER_DEFINITION_TAG);
static TAG_REFERENCE_DEFINITION(character_unit_reference, UNIT_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(character_style_reference, STYLE_DEFINITION_TAG);
static TAG_REFERENCE_DEFINITION(character_actor_variant_reference, ACTOR_VARIANT_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(character_major_character_reference, CHARACTER_DEFINITION_TAG);

TAG_GROUP(character, CHARACTER_DEFINITION_TAG, 1, sizeof(character_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_long_flags, "Character flags", &character_flags },
	FIELD_PAD(24),
	{ _field_tag_reference, "parent character", &character_parent_character_reference },
	{ _field_tag_reference, "unit", &character_unit_reference },
	{ _field_tag_reference, "style", &character_style_reference },
	{ _field_tag_reference, "actor variant", &character_actor_variant_reference },
	{ _field_tag_reference, "major character", &character_major_character_reference },
	{ _field_string_id, "model variant" },
	FIELD_PAD(76),
	{ _field_block, "general properties", &character_general_block },
	FIELD_PAD(12),
	{ _field_block, "vitality properties", &character_vitality_block },
	{ _field_block, "perception properties", &character_perception_block },
	FIELD_PAD(12),
	{ _field_block, "Look properties", &character_look_block },
	{ _field_block, "Movement properties", &character_movement_block },
	{ _field_block, "Engage properties", &character_engage_block },
	FIELD_EXPLANATION("Danger Values", "Danger values can be found in the ai-globals section of the globals tag."),
	{ _field_block, "Evasion properties", &character_evasion_block },
	{ _field_block, "Cover properties", &character_cover_block },
	{ _field_block, "search properties", &character_search_block },
	{ _field_block, "pre-search properties", &character_presearch_block },
	{ _field_block, "weapons properties", &character_weapons_block },
	FIELD_PAD(24),
	{ _field_block, "grenades properties", &character_grenades_block },
	FIELD_TERMINATOR
};

/* ---------- tag code */

static char *format_attitude_properties_block(long tag_index, tag_block *block, long element_index, char *string)
{
	strcpy(string, global_attitude_names[element_index]);

	return string;
}

static bool character_vitality_properties_postprocess(long tag_index, character_vitality_properties *properties, bool for_editing)
{
	if (!for_editing)
	{
		if (properties->current_damage_decay_time == 0.0f)
		{
			properties->runtime_current_damage_decay_rate = 100.0f;
		}
		else
		{
			properties->runtime_current_damage_decay_rate = 1.0f / (properties->current_damage_decay_time * TICKS_PER_SECOND);
		}

		if (properties->recent_damage_decay_time == 0.0f)
		{
			properties->runtime_recent_damage_decay_rate = 100.0f;
		}
		else
		{
			properties->runtime_recent_damage_decay_rate = 1.0f / (properties->recent_damage_decay_time * TICKS_PER_SECOND);
		}

		properties->runtime_current_damage_decay_delay = properties->current_damage_decay_delay * TICKS_PER_SECOND;
		properties->runtime_recent_damage_decay_delay = properties->recent_damage_decay_delay * TICKS_PER_SECOND;
	}

	return true;
}

static bool character_perception_properties_postprocess(long tag_index, character_perception_properties *properties, bool for_editing)
{
	if (!for_editing)
	{
		properties->runtime_awareness_delta_combat = (properties->combat_awareness_time > 0.0f) ? 1.0f / (properties->combat_awareness_time * TICKS_PER_SECOND) : 0.0f;
		properties->runtime_awareness_delta_guard = (properties->guard_awareness_time > 0.0f) ? 1.0f / (properties->guard_awareness_time * TICKS_PER_SECOND) : 0.0f;
		properties->runtime_awareness_delta_non_combat = (properties->non_combat_awareness_time > 0.0f) ? 1.0f / (properties->non_combat_awareness_time * TICKS_PER_SECOND) : 0.0f;
	}

	return true;
}

static bool character_look_properties_postprocess(long tag_index, character_look_properties *properties, bool for_editing)
{
	if (!for_editing)
	{
		properties->runtime_maximum_aiming_deviation_cosine.yaw = cosine(properties->maximum_aiming_deviation.yaw);
		properties->runtime_maximum_aiming_deviation_cosine.pitch = cosine(properties->maximum_aiming_deviation.pitch);
		properties->runtime_maximum_looking_deviation_cosine.yaw = cosine(properties->maximum_looking_deviation.yaw);
		properties->runtime_maximum_looking_deviation_cosine.pitch = cosine(properties->maximum_looking_deviation.pitch);
	}

	return true;
}

static bool character_evasion_properties_postprocess(long tag_index, character_evasion_properties *properties, bool for_editing)
{
	if (!for_editing)
	{
		if (properties->evasion_chance > 1.0f)
		{
			properties->evasion_chance = 1.0f;
		}

		properties->runtime_evasion_chance_per_tick = 1.0f - pow(1.0f - properties->evasion_chance, 1.0 / TICKS_PER_SECOND);
	}

	return true;
}

static bool grenade_properties_postprocess(long tag_index, character_grenade_properties *properties, bool for_editing)
{
	if (!for_editing)
	{
		properties->grenade_maximum_velocity /= TICKS_PER_SECOND;
	}

	return true;
}

#endif // TAG_BUILD

/* ---------- public code */

character_general_properties *character_definition_general_properties_get(long character_definition_index)
{
	character_general_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->general.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->general, 0, character_general_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_vitality_properties *character_definition_vitality_properties_get(long character_definition_index)
{
	character_vitality_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->vitality.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->vitality, 0, character_vitality_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_perception_properties *character_definition_perception_properties_get(long character_definition_index)
{
	character_perception_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->perception.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->perception, 0, character_perception_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_movement_properties *character_definition_movement_properties_get(long character_definition_index)
{
	character_movement_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->movement.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->movement, 0, character_movement_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_engage_properties *character_definition_engage_properties_get(long actor_index, long character_definition_index)
{
	character_engage_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style)
		{
			attitude = style->attitude;
		}

		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->engage.count > 0)
		{
			if (attitude < character_definition->engage.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->engage, attitude, character_engage_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->engage, 0, character_engage_properties);
			}

			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_evasion_properties *character_definition_evasion_properties_get(long actor_index, long character_definition_index)
{
	character_evasion_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style)
		{
			attitude = style->attitude;
		}

		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->evasion.count > 0)
		{
			if (attitude < character_definition->evasion.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->evasion, attitude, character_evasion_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->evasion, 0, character_evasion_properties);
			}

			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_cover_properties *character_definition_cover_properties_get(long actor_index, long character_definition_index)
{
	character_cover_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style)
		{
			attitude = style->attitude;
		}

		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->cover.count > 0)
		{
			if (attitude < character_definition->cover.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->cover, attitude, character_cover_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->cover, 0, character_cover_properties);
			}

			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_search_properties *character_definition_search_properties_get(long actor_index, long character_definition_index)
{
	character_search_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style)
		{
			attitude = style->attitude;
		}

		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->search.count > 0)
		{
			if (attitude < character_definition->search.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->search, attitude, character_search_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->search, 0, character_search_properties);
			}

			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_presearch_properties *character_definition_presearch_properties_get(long actor_index, long character_definition_index)
{
	character_presearch_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style)
		{
			attitude = style->attitude;
		}

		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->presearch.count > 0)
		{
			if (attitude < character_definition->presearch.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->presearch, attitude, character_presearch_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->presearch, 0, character_presearch_properties);
			}

			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_look_properties *character_definition_look_properties_get(long character_definition_index)
{
	character_look_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		character_definition *character_definition = character_definition_get(character_definition_index);

		if (character_definition->look.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->look, 0, character_look_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_weapon_properties *actor_weapon_properties_get(long actor_index)
{
	character_weapon_properties *result = NULL;
	long weapon_index = actor_get_weapon(actor_index);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = (weapon_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
		long weapon_definition_index = weapon->definition_index;
		result = character_weapon_properties_get(actor_index, weapon_definition_index);
	}

	return result;
}

character_weapon_properties *character_weapon_properties_get(long actor_index, long weapon_definition_index)
{
	character_weapon_properties *result = NULL;
	actor_datum *actor = actor_get(actor_index);
	long character_definition_index = actor->meta.character_definition_index;
	character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = character_definition_get(character_definition_index);

		for (short index = 0; index < character_definition->weapon.count; index++)
		{
			character_weapon_properties *weapon_properties = TAG_BLOCK_GET_ELEMENT(&character_definition->weapon, index, character_weapon_properties);

			if (weapon_properties->weapon.index == weapon_definition_index)
			{
				result = weapon_properties;
				goto done;
			}
		}

		character_definition_index = character_definition->parent_reference.index;
	}

done:
	return result;
}

character_grenade_properties *actor_grenade_properties_get(long actor_index)
{
	character_grenade_properties *result = NULL;
	actor_datum *actor = actor_get(actor_index);

	short grenade_type = unit_get_current_grenade_type(actor->meta.unit_index);

	if (grenade_type != NONE)
	{
		result = character_grenade_properties_get(actor->meta.character_definition_index, grenade_type);
	}

	return result;
}

character_grenade_properties *character_grenade_properties_get(long character_definition_index, short type)
{
	character_grenade_properties *result = NULL;
	character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = character_definition_get(character_definition_index);

		for (short grenade_block_index = 0; grenade_block_index < character_definition->grenades.count; grenade_block_index++)
		{
			character_grenade_properties *grenade_properties = TAG_BLOCK_GET_ELEMENT(&character_definition->grenades, grenade_block_index, character_grenade_properties);

			if (grenade_properties->grenade_type == type)
			{
				result = grenade_properties;
				goto done;
			}
		}

		character_definition_index = character_definition->parent_reference.index;
	}

done:
	return result;
}
