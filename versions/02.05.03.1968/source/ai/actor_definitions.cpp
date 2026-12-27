/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_definitions.h"
#include "ai/actor_types.h"
#include "ai/styles.h"
#include "cseries/cseries_errors.h"
#include "items/equipment_definitions.h"
#include "items/projectile_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"

/* ---------- prototypes */

static bool actor_definition_postprocess(long tag_index, bool for_editing);
static bool actor_variant_definition_postprocess(long tag_index, bool for_editing);

/* ---------- tag definitions */

static TAG_REFERENCE_DEFINITION(actor_definition_reference, ACTOR_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(actor_variant_major_variant_reference, ACTOR_VARIANT_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(actor_variant_unit_reference, UNIT_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(actor_weapon_reference, WEAPON_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(actor_variant_style_reference, STYLE_DEFINITION_TAG);

TAG_FLAGS(actor_flags, NUMBER_OF_ACTOR_DEFINITION_FLAGS)
{
	"can see in darkness",
	"sneak uncovering target",
	"sneak uncovering pursuit position",
	"unused",
	"shoot at target's last location",
	"try to stay still when crouched",
	"crouch when not in combat",
	"crouch when guarding",
	"unused",
	"must crouch to shoot",
	"panic when surprised",
	"always charge at enemies",
	"gets in vehicles with player",
	"start firing before aligned",
	"standing must move forward",
	"crouching must move forward",
	"defensive crouch while charging",
	"use stalking behavior",
	"stalking freeze if exposed",
	"always berserk in attacking mode",
	"berserking uses panicked movement",
	"flying",
	"panicked by unopposable enemy",
	"crouch when hiding from unopposable",
	"always charge in 'attacking' mode",
	"dive off ledges",
	"swarm",
	"suicidal melee attack",
	"cannot move while crouching",
	"fixed crouch facing",
	"crouch when in line of fire",
	"avoid friends' line of fire"
};

TAG_FLAGS(actor_more_flags, NUMBER_OF_ACTOR_DEFINITION_FLAGS2)
{
	"avoid all enemy attack vectors",
	"must stand to fire",
	"must stop to fire",
	"disallow vehicle combat",
	"pathfinding ignores danger",
	"panic in groups",
	"no corpse shooting"
};

GLOBAL_TAG_ENUM(actor_type_enum, NUMBER_OF_ACTOR_TYPES)
{
	"elite",
	"jackal",
	"grunt",
	"hunter",
	"engineer",
	"assassin",
	"player",
	"marine",
	"crew",
	"combat form",
	"infection form",
	"carrier form",
	"monitor",
	"sentinel",
	"none",
	"mounted weapon"
};

TAG_ENUM(actor_defensive_crouch_type_enum, NUMBER_OF_DEFENSIVE_CROUCH_TYPES)
{
	"never",
	"danger",
	"low shields",
	"hide behind shield",
	"any target",
	"flood shamble"
};

TAG_ENUM(actor_danger_trigger_enum, 10)
{
	"never",
	"visible",
	"shooting",
	"shooting near us",
	"damaging us",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused"
};

TAG_GROUP(actor, ACTOR_DEFINITION_TAG, ACTOR_DEFINITION_VERSION, sizeof(actor_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, actor_definition_postprocess)
{
	{ _field_long_flags, "flags", &actor_flags },
	{ _field_long_flags, "more flags", &actor_more_flags },
	FIELD_PAD(12),
	{ _field_enum, "type", &actor_type_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("perception", ""),
	{ _field_real, "max vision distance:world units#maximum range of sight" },
	{ _field_angle, "central vision angle:degrees#horizontal angle within which we see targets out to our maximum range" },
	{ _field_angle, "max vision angle:degrees#maximum horizontal angle within which we see targets at range" },
	FIELD_PAD(4),
	{ _field_angle, "peripheral vision angle:degrees#maximum horizontal angle within which we can see targets out of the corner of our eye" },
	{ _field_real, "peripheral distance:world units#maximum range at which we can see targets our of the corner of our eye" },
	FIELD_PAD(4),
	{ _field_real_vector3d, "standing gun offset#offset of gun from feet when standing (x=forward, y=left, z=up)" },
	{ _field_real_vector3d, "crouching gun offset#offset of gun from feet when crouch (x=forward, y=left, z=up)" },
	{ _field_real, "hearing distance:world units#maximum range at which sounds can be heard" },
	{ _field_real, "notice projectile chance:[0,1]#random chance of noticing a dangerous enemy projectile (e.g. grenade)" },
	{ _field_real, "notice vehicle chance:[0,1]#random chance of noticing a dangerous vehicle" },
	FIELD_PAD(8),
	{ _field_real, "combat perception time:seconds#time required to acknowledge a visible enemy when we are already in combat or searching for them" },
	{ _field_real, "guard perception time:seconds#time required to acknowledge a visible enemy when we have been alerted" },
	{ _field_real, "non-combat perception time:seconds#time required to acknowledge a visible enemy when we are not alerted" },
	FIELD_PAD(12),
	FIELD_PAD(8),
	FIELD_EXPLANATION("movement", ""),
	FIELD_PAD(8),
	{ _field_real, "dive from grenade chance:[0,1]#chance of running a dive animation when moving away from a grenade" },
	{ _field_real, "pathfinding radius:world units" },
	FIELD_PAD(4),
	{ _field_real, "stationary movement dist:world units#movement distance which is considered 'stationary' for considering whether we crouch" },
	{ _field_real, "free-flying sidestep:world units#distance which we allow sidestepping for flying units" },
	{ _field_angle, "begin moving angle:degrees#we must be facing this close to our target before we start applying the throttle (default: 180 degrees)" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("looking", ""),
	{ _field_real_euler_angles2d, "maximum aiming deviation:degrees#how far we can turn our weapon" },
	{ _field_real_euler_angles2d, "maximum looking deviation:degrees#how far we can turn our head" },
	{ _field_angle, "noncombat look delta L:degrees#how far we can turn our head left away from our aiming vector when not in combat" },
	{ _field_angle, "noncombat look delta R:degrees#how far we can turn our head right away from our aiming vector when not in combat" },
	{ _field_angle, "combat look delta L:degrees#how far we can turn our head left away from our aiming vector when in combat" },
	{ _field_angle, "combat look delta R:degrees#how far we can turn our head right away from our aiming vector when in combat" },
	{ _field_real_euler_angles2d, "idle aiming range:degrees#range in which we select random directions to aim in" },
	{ _field_real_euler_angles2d, "idle looking range:degrees#range in which we select random directions to look at" },
	{ _field_real_bounds, "event look time modifier#multiplier for how long we look at interesting events (zero = unchanged)" },
	{ _field_real_bounds, "noncombat idle facing:seconds#rate at which we change facing when looking around randomly when not in combat" },
	{ _field_real_bounds, "noncombat idle aiming:seconds#rate at which we change aiming directions when looking around randomly when not in combat" },
	{ _field_real_bounds, "noncombat idle looking:seconds#rate at which we change look around randomly when not in combat" },
	{ _field_real_bounds, "guard idle facing:seconds#rate at which we change facing when looking around randomly when guarding" },
	{ _field_real_bounds, "guard idle aiming:seconds#rate at which we change aiming directions when looking around randomly when guarding" },
	{ _field_real_bounds, "guard idle looking:seconds#rate at which we change look around randomly when guarding" },
	{ _field_real_bounds, "combat idle facing:seconds#rate at which we change facing when looking around randomly when searching or in combat" },
	{ _field_real_bounds, "combat idle aiming:seconds#rate at which we change aiming directions when looking around randomly when searching or in combat" },
	{ _field_real_bounds, "combat idle looking:seconds#rate at which we change look around randomly when searching or in combat" },
	FIELD_PAD(8),
	FIELD_PAD(16),
	{ _field_tag_reference, "DO NOT USE: weapon", &actor_weapon_reference },
	FIELD_PAD(268),
	{ _field_tag_reference, "DO NOT USE: projectile", &global_projectile_reference },
	FIELD_EXPLANATION("unopposable", ""),
	{ _field_enum, "unreachable danger trigger#danger level of an unreachable enemy which will trigger a retreat if it continues over time", &actor_danger_trigger_enum },
	{ _field_enum, "vehicle danger trigger#danger level of a vehicle-based enemy which will trigger a retreat if it continues over time", &actor_danger_trigger_enum },
	{ _field_enum, "player danger trigger#danger level of an enemy player which will trigger a retreat if it continues over time", &actor_danger_trigger_enum },
	FIELD_PAD(2),
	{ _field_real_bounds, "danger trigger time:seconds#how long it takes for an unopposable enemy that has the above danger level to trigger a retreat" },
	{ _field_short_integer, "friends killed trigger#if this many of our friends are killed by an unopposable enemy, we trigger a retreat (zero = never use this as a retreat condition)" },
	{ _field_short_integer, "friends retreating trigger#if this many of our friends are retreating from an unopposable enemy, we retreat as well (zero = never use this as a retreat condition)" },
	FIELD_PAD(12),
	{ _field_real_bounds, "retreat time:seconds#how long we retreat from an unopposable enemy for" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("panic", ""),
	{ _field_real_bounds, "cowering time:seconds#how long we hide in cover after being panicked" },
	{ _field_real, "friend killed panic chance:[0,1]#chance of panicking when we see a friend killed near us and the enemy is looking at us too" },
	{ _field_enum, "leader type#if we see a friend of this type killed we have a chance of panicking", &actor_type_enum },
	FIELD_PAD(2),
	{ _field_real, "leader killed panic chance:[0,1]#chance of panicking when we see a leader killed" },
	{ _field_real, "panic damage threshold:[0,1]#panic if we take this much body damage in a short period of time" },
	{ _field_real, "surprise distance:world units#the distance at which newly acknowledged props or weapon impacts are considered 'close' for surprise purposes" },
	FIELD_PAD(28),
	FIELD_EXPLANATION("defensive", "danger values: being aimed at: 0.7\nan enemy shooting in our general direction: 1.2\nan enemy shooting directly at us: 1.6\nan enemy damaging us: 2.0"),
	{ _field_real_bounds, "hide behind cover time:seconds#how long we stay behind cover after seeking cover" },
	{ _field_real, "hide target-not-visible time:seconds#if this is non-zero then we will only seek cover if our target has not been visible recently" },
	{ _field_real, "hide shield fraction:[0,1]#elites and jackals only seek cover if their shield falls below this value" },
	{ _field_real, "attack shield fraction:[0,1]#elites and jackals only come out from cover to attack if they have this much shields" },
	{ _field_real, "pursue shield fraction:[0,1]#elites and jackals only come out from cover to pursue if they have this much shields" },
	FIELD_PAD(16),
	{ _field_enum, "defensive crouch type", &actor_defensive_crouch_type_enum },
	FIELD_PAD(2),
	{ _field_real, "attacking crouch threshold#when in attacking mode, if our crouch type is based on shields, we crouch when our shields are below this number; if our crouch type is based on danger, we crouch when our danger is above this number" },
	{ _field_real, "defending crouch threshold#when in defending mode, if our crouch type is based on shields, we crouch when our shields are below this number; if our crouch type is based on danger, we crouch when our danger is above this number" },
	{ _field_real, "min stand time:seconds#minimum time to remain standing (zero = default)" },
	{ _field_real, "min crouch time:seconds#minimum time to remain crouching (zero = default)" },
	{ _field_real, "defending hide time modifier#how much longer we hide behind cover for when in the defending state (zero = unchanged)" },
	{ _field_real, "attacking evasion threshold#when in attacking mode, we consider seeking cover or evading when our danger gets this high" },
	{ _field_real, "defending evasion threshold#when in defending mode, we consider seeking cover or evading when our danger gets this high" },
	{ _field_real, "evasion seek-cover chance:[0,1]#chance of seeking cover (otherwise we just evade)" },
	{ _field_real, "evasion delay time:seconds#minimum time period between evasion moves" },
	{ _field_real, "max seek-cover distance:world units#maximum distance we will consider going to find cover (zero = default)" },
	{ _field_real, "cover damage threshold:[0,1]#how much damage we must take before we are allowed to seek cover (zero = always allowed to)" },
	{ _field_real, "stalking discovery time:seconds#if our target sees us for this long while we are stalking them, our cover is blown and we do something else (zero = never stop stalking)" },
	{ _field_real, "stalking max distance:world units#distance outside of which we don't bother stalking" },
	{ _field_angle, "stationary facing angle:angle#angle outside of which we must abandon a stationary facing direction and suffer any penalties" },
	{ _field_real, "change-facing stand time:seconds#how long we must stand up for after changing our fixed stationary facing" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("pursuit", ""),
	{ _field_real_bounds, "uncover delay time:seconds#time to look at target's position after it becomes visible" },
	{ _field_real_bounds, "target search time:seconds#time we search at target's position" },
	{ _field_real_bounds, "pursuit-position time:seconds#time we search at a pursuit position" },
	{ _field_short_integer, "num positions (coord):[0,n]#number of pursuit positions to check when in coordinated group search mode" },
	{ _field_short_integer, "num positions (normal):[0,n]#number of pursuit positions to check when in normal search mode" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("berserk", ""),
	{ _field_real, "melee attack delay:seconds#how long we must wait between attempting melee attacks" },
	{ _field_real, "melee fudge factor:world units#fudge factor that offsets how far in front of the target we start our attack (negative = we try to time our attack so that we go _through_ the target). this should be close to zero, but might be bigger for suiciding units" },
	{ _field_real, "melee charge time:seconds#how long we can stay in the charging state trying to reach our target before we give up" },
	{ _field_real_bounds, "melee leap range:world units#we can launch leaping melee attacks at targets within these ranges (zero = can't leap)" },
	{ _field_real, "melee leap velocity:world units per tick#how fast we spring at targets when launching a leaping melee attack" },
	{ _field_real, "melee leap chance:[0,1]#chance of launching a leaping melee attack at a ground-based target (we always leap at flying targets)" },
	{ _field_real, "melee leap ballistic:[0,1]#fraction that controls how ballistic our leaping melee trajectory is" },
	{ _field_real, "berserk damage amount:[0,1]#amount of body damage in a short time that makes us berserk" },
	{ _field_real, "berserk damage threshold:[0,1]#how low our body health must get before we will consider berserking" },
	{ _field_real, "berserk proximity:world units#if we ever get this close to a target, we berserk" },
	{ _field_real, "suicide sensing dist:world units#when we are this close to a target, we check to see if they're getting away and if so blow up" },
	{ _field_real, "berserk grenade chance:[0,1]#chance of berserking when we have a dangerous projectile stuck to us" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("firing positions", ""),
	{ _field_real_bounds, "guard position time:seconds#time after which we decide to change guard positions (zero = never)" },
	{ _field_real_bounds, "combat position time:seconds#time after which we change combat firing positions" },
	{ _field_real, "old position avoid dist:world units#distance we try and stay from our last discarded firing position" },
	{ _field_real, "friend avoid dist:world units#distance we try and stay from any friends" },
	FIELD_PAD(40),
	FIELD_EXPLANATION("communication", ""),
	{ _field_real_bounds, "noncombat idle speech time:seconds#time between idle vocalizations when we are not in combat" },
	{ _field_real_bounds, "combat idle speech time:seconds#time between idle vocalizations when we are in combat or searching" },
	FIELD_PAD(48),
	FIELD_PAD(128),
	{ _field_tag_reference, "DO NOT USE: major upgrade", &actor_definition_reference },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

TAG_FLAGS(actor_variant_flags, NUMBER_OF_ACTOR_VARIANT_DEFINITION_FLAGS)
{
	"can shoot while flying",
	"interpolate color in HSV",
	"has unlimited grenades",
	"moveswitch stay w/ friends",
	"active camouflage",
	"super active camouflage",
	"cannot use ranged weapons",
	"prefer passenger seat"
};

TAG_ENUM(actor_variant_trajectory_type_enum, 3)
{
	"toss",
	"lob",
	"bounce"
};

TAG_ENUM(actor_variant_grenade_stimulus_enum, 3)
{
	"never",
	"visible target",
	"seek cover"
};

TAG_ENUM(actor_variant_movement_type_enum, 3)
{
	"always run",
	"always crouch",
	"switch types"
};

TAG_ENUM(actor_variant_special_fire_mode_enum, NUMBER_OF_ACTOR_SPECIAL_FIRE_MODES)
{
	"none",
	"overcharge",
	"secondary trigger"
};

TAG_ENUM(actor_variant_special_fire_situation_enum, NUMBER_OF_ACTOR_SPECIAL_FIRE_SITUATIONS)
{
	"never",
	"enemy visible",
	"enemy out of sight",
	"strafing"
};

TAG_BLOCK(actor_variant_change_colors_block, NUMBER_OF_OBJECT_CHANGE_COLORS, sizeof(actor_variant_change_colors), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "color lower bound" },
	{ _field_real_rgb_color, "color upper bound" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

TAG_GROUP(actor_variant, ACTOR_VARIANT_DEFINITION_TAG, ACTOR_VARIANT_DEFINITION_VERSION, sizeof(actor_variant_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, actor_variant_definition_postprocess)
{
	{ _field_long_flags, "flags", &actor_variant_flags },
	{ _field_tag_reference, "actor definition", &actor_definition_reference },
	{ _field_tag_reference, "unit", &actor_variant_unit_reference },
	{ _field_tag_reference, "major variant", &actor_variant_major_variant_reference },
	{ _field_tag_reference, "variant style", &actor_variant_style_reference },
	{ _field_real, "scariness" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("movement switching", "note: only the flood combat forms will ever try to switch movement types voluntarily during combat"),
	{ _field_enum, "movement type#when we have a choice of movement types, which type we will use", &actor_variant_movement_type_enum },
	FIELD_PAD(2),
	{ _field_real, "initial crouch chance:[0,1]#actors that start their movement try to maintain this fraction of crouched actors" },
	{ _field_real_bounds, "crouch time:seconds#when switching movement types, how long we will stay crouched for before running" },
	{ _field_real_bounds, "run time:seconds#when switching movement types, how long we will run for before slowing to a crouch" },
	FIELD_EXPLANATION("ranged combat", ""),
	{ _field_tag_reference, "weapon", &actor_weapon_reference },
	{ _field_real, "maximum firing distance:world units#we can only fire our weapon at targets within this distance" },
	{ _field_real, "rate of fire#how many times per second we pull the trigger (zero = continuously held down)" },
	{ _field_angle, "projectile error:degrees#error added to every projectile we fire" },
	{ _field_real_bounds, "first burst delay time:seconds" },
	{ _field_real, "new-target firing pattern time:seconds" },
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
	{ _field_real, "damage per second#only used if weapon damage modifier is zero... how much damage we should deliver to the target per second while firing a burst at them (zero = use weapon default)" },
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
	FIELD_EXPLANATION("firing patterns", 
		"a firing pattern lets you modify the properties of an actor's burst geometry. actors choose which firing pattern to use based on their current state:\n"
		"     'new-target' when the target just appeared\n"
		"     'moving' when the actor is moving\n"
		"     'berserk' if the actor is berserk\n"
		"if none of these apply, no firing pattern is used.\n"
		"\n"
		"the default values in the burst geometry are multiplied by any non-zero modifiers in the firing pattern."),
	{ _field_real, "new-target burst duration#burst duration multiplier for newly appeared targets (zero = unchanged)" },
	{ _field_real, "new-target burst separation#burst separation multiplier for newly appeared targets (zero = unchanged)" },
	{ _field_real, "new-target rate of fire#rate-of-fire multiplier for newly appeared targets (zero = unchanged)" },
	{ _field_real, "new-target projectile error#error multiplier for newly appeared targets (zero = unchanged)" },
	FIELD_PAD(8),
	{ _field_real, "moving burst duration#burst duration multiplier when the actor is moving (zero = unchanged)" },
	{ _field_real, "moving burst separation#burst separation multiplier when the actor is moving (zero = unchanged)" },
	{ _field_real, "moving rate of fire#rate-of-fire multiplier when the actor is moving (zero = unchanged)" },
	{ _field_real, "moving projectile error#error multiplier when the actor is moving (zero = unchanged)" },
	FIELD_PAD(8),
	{ _field_real, "berserk burst duration#burst duration multiplier when the actor is berserk (zero = unchanged)" },
	{ _field_real, "berserk burst separation#burst separation multiplier when the actor is berserk (zero = unchanged)" },
	{ _field_real, "berserk rate of fire#rate-of-fire multiplier when the actor is berserk (zero = unchanged)" },
	{ _field_real, "berserk projectile error#error multiplier when the actor is berserk (zero = unchanged)" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("special-case firing properties", ""),
	{ _field_real, "super-ballistic range#we try to aim our shots super-ballistically if target is outside this range (zero = never)" },
	{ _field_real, "bombardment range#we offset our burst targets randomly by this range when firing at non-visible enemies (zero = never)" },
	{ _field_real, "modified vision range#any custom vision range that this actor variant has (zero = normal)" },
	{ _field_enum, "special-fire mode#the type of special weapon fire that we can use", &actor_variant_special_fire_mode_enum },
	{ _field_enum, "special-fire situation#when we will decide to use our special weapon fire mode", &actor_variant_special_fire_situation_enum },
	{ _field_real, "special-fire chance:[0,1]#how likely we are to use our special weapon fire mode" },
	{ _field_real, "special-fire delay:seconds#how long we must wait between uses of our special weapon fire mode" },
	FIELD_EXPLANATION("berserking and melee", ""),
	{ _field_real, "melee range:world units#how close an enemy target must get before triggering a melee charge" },
	{ _field_real, "melee abort range:world units#if our target gets this far away from us, we stop trying to melee them" },
	{ _field_real_bounds, "berserk firing ranges:world units#if we are outside maximum range, we advance towards target, stopping when we reach minimum range" },
	{ _field_real, "berserk melee range:world units#while berserking, how close an enemy target must get before triggering a melee charge" },
	{ _field_real, "berserk melee abort range:world units#while berserking, if our target gets this far away from us, we stop trying to melee them" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("grenades", ""),
	{ _field_enum, "grenade type#type of grenades that we throw", &global_grenade_type_enum },
	{ _field_enum, "trajectory type#how we throw our grenades", &actor_variant_trajectory_type_enum },
	{ _field_enum, "grenade stimulus#what causes us to consider throwing a grenade", &actor_variant_grenade_stimulus_enum },
	{ _field_short_integer, "minimum enemy count#how many enemies must be within the radius of the grenade before we will consider throwing there" },
	{ _field_real, "enemy radius:world units#we consider enemies within this radius when determining where to throw" },
	FIELD_PAD(4),
	{ _field_real, "grenade velocity:world units per second#how fast we can throw our grenades" },
	{ _field_real_bounds, "grenade ranges:world units#ranges within which we will consider throwing a grenade" },
	{ _field_real, "collateral damage radius:world units#we won't throw if there are friendlies around our target within this range" },
	{ _field_real_fraction, "grenade chance:[0,1]#how likely we are to throw a grenade" },
	{ _field_real, "grenade check time:seconds#for continuous stimuli (e.g. visible target), how often we check to see if we want to throw a grenade" },
	{ _field_real, "encounter grenade timeout:seconds#we cannot throw grenades if someone else in our encounter threw one this recently" },
	FIELD_PAD(20),
	FIELD_EXPLANATION("items", ""),
	{ _field_tag_reference, "equipment#equipment item to drop when we die", &global_equipment_reference },
	{ _field_short_integer_bounds, "grenade count#number of grenades that we start with" },
	{ _field_real, "dont drop grenades chance:[0,1]#how likely we are not to drop any grenades when we die, even if we still have some" },
	{ _field_real_bounds, "drop weapon loaded#amount of ammo loaded into the weapon that we drop (in fractions of a clip, e.g. 0.3 to 0.5)" },
	{ _field_short_integer_bounds, "drop weapon ammo#total number of rounds in the weapon that we drop (ignored for energy weapons)" },
	FIELD_PAD(28),
	FIELD_EXPLANATION("unit", ""),
	{ _field_real, "body vitality#maximum body vitality of our unit" },
	{ _field_real, "shield vitality#maximum shield vitality of our unit" },
	{ _field_real, "shield sapping radius:world units#how far away we can drain the player's shields" },
	{ _field_short_integer, "forced shader permutation#if nonzero, overrides the unit's shader permutation" },
	FIELD_PAD(2),
	FIELD_PAD(16),
	FIELD_PAD(12),
	{ _field_block, "change colors", &actor_variant_change_colors_block },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_actor_variant_reference, ACTOR_VARIANT_DEFINITION_TAG);

/* ---------- code */

static bool actor_definition_postprocess(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		actor_definition *definition = (actor_definition *)tag_get(ACTOR_DEFINITION_TAG, tag_index);

		if (definition->unused_grenade_reference.index != NONE ||
			definition->unused_major_upgrade_reference.index != NONE ||
			definition->unused_ranged_weapon_reference.index != NONE)
		{
			error(_error_silent, "actor definition %s has values in tag reference fields that should be left unused!", tag_get_name(tag_index));
		}
	}

	return true;
}

static bool actor_variant_definition_postprocess(long tag_index, bool for_editing)
{
	return true;
}
