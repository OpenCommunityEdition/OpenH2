/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/styles.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "items/weapons.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\ai\\character_definitions.cpp"

enum e_perception_mode
{
	_perception_mode_alert = 0,
	_perception_mode_vehicle,
	_perception_mode_focused,
	_perception_mode_idle,
	k_perception_mode_count
};

#ifdef TAG_BUILD

/* ---------- structures */

struct character_presearch_properties_v1
{
	unsigned long flags;
	real min_presearch_time;
	real max_presearch_time;
	real min_certainty_radius;
	real max_uncover_distance;
};

struct character_charge_properties_v1
{
	unsigned long flags;
	real melee_attack_range;
	real melee_abort_range;
	real melee_attack_timer;
	real melee_attack_delay_timer;
	real melee_leap_range_lower_bound;
	real melee_leap_range_upper_bound;
	real melee_leap_velocity;
	real melee_leap_chance;
	real melee_leap_ballistic;
};

struct character_charge_properties_v2
{
	unsigned long flags;
	real melee_consider_range;
	real melee_attack_range;
	real melee_abort_range;
	real melee_attack_timer;
	real melee_attack_delay_timer;
	real melee_leap_range_lower_bound;
	real melee_leap_range_upper_bound;
	real melee_leap_velocity;
	real melee_leap_chance;
	real melee_leap_ballistic;
};

struct character_charge_properties_v3
{
	unsigned long flags;
	real melee_consider_range;
	real melee_attack_range;
	real melee_abort_range;
	real melee_attack_timer;
	real melee_attack_delay_timer;
	real melee_leap_range_lower_bound;
	real melee_leap_range_upper_bound;
	real melee_leap_ideal_velocity;
	real melee_leap_max_velocity;
	real melee_leap_chance;
	real melee_leap_ballistic;
};

struct character_weapon_properties_v1
{
	unsigned long flags;
	tag_reference weapon;
	real maximum_firing_distance;
	real rate_of_fire;
	real projectile_error;
	real first_burst_delay_time_lower_bound;
	real first_burst_delay_time_upper_bound;
	real surprise_delay_time;
	real surprise_fire_wildly_time;
	real death_fire_wildly_chance;
	real death_fire_wildly_time;
	real desired_combat_range_lower_bound;
	real desired_combat_range_upper_bound;
	real_vector3d gun_offset_stand;
	real_vector3d gun_offset_crouch;
	real target_tracking;
	real target_leading;
	real weapon_damage_modifier;
	real minimum_firing_range;
	real burst_origin_radius;
	real burst_origin_angle;
	real burst_return_length_lower_bound;
	real burst_return_length_upper_bound;
	real burst_return_angle;
	real burst_duration_lower_bound;
	real burst_duration_upper_bound;
	real burst_separation_lower_bound;
	real burst_separation_upper_bound;
	real burst_angular_velocity;
	real special_damage_modifier;
	real special_projectile_error;
	real super_ballistic_range;
	real bombardment_range;
	short special_fire_mode;
	short special_fire_situation;
	real special_fire_chance;
	real special_fire_delay;
	real drop_weapon_loaded_lower_bound;
	real drop_weapon_loaded_upper_bound;
	short drop_weapon_ammo_lower_bound;
	short drop_weapon_ammo_upper_bound;
	real max_special_target_distance;
	real ballistic_firing_lower_bound;
	real ballistic_firing_upper_bound;
	real ballistic_fraction_lower_bound;
	real ballistic_fraction_upper_bound;
};

struct character_vehicle_properties_v1
{
	tag_reference unit;
	unsigned long flags;
	real ai_pathfinding_radius;
	real ai_destination_radius;
	real ai_decel_distance;
	real ai_turning_radius;
	real ai_inner_turning_radius;
	real ai_ideal_turning_radius;
	real ai_banshee_steering_maximum;
	real ai_max_steering_angle;
	real ai_max_steering_delta;
	real ai_oversteering_scale;
	real ai_oversteering_lower_bound;
	real ai_oversteering_upper_bound;
	real ai_sideslip_distance;
	real ai_throttle_maximum;
	real ai_goal_min_throttle_scale;
	real ai_turn_min_throttle_scale;
	real ai_direction_min_throttle_scale;
	real ai_acceleration_scale;
	real ai_charge_repeat_timeout;
	real ai_strafing_abort_range;
	real ai_avoidance_distance;
	real ai_charge_look_ahead_time;
	real ai_allowable_aim_deviation_angle;
	real ai_cover_min_distance;
	real ai_cover_time;
	real ai_charge_consider_distance;
	real ai_charge_abort_distance;
};

struct character_definition_v1
{
	unsigned long flags;
	tag_reference parent_reference;
	tag_reference unit_reference;
	tag_reference style_reference;
	tag_reference major_character_reference;
	string_id model_variant;
	tag_block general;
	tag_block placement;
	tag_block vitality;
	tag_block perception;
	tag_block retreat;
	tag_block look;
	tag_block movement;
	tag_block engage;
	tag_block evasion;
	tag_block cover;
	tag_block search;
	tag_block presearch;
	tag_block weapon;
	tag_block grenades;
	tag_block charge;
	tag_block ready;
	tag_block vehicles;
	tag_block idle;
};

struct character_definition_v2
{
	unsigned long flags;
	tag_reference parent_reference;
	tag_reference unit_reference;
	tag_reference style_reference;
	tag_reference major_character_reference;
	string_id model_variant;
	tag_reference creature_reference;
	tag_block general;
	tag_block vitality;
	tag_block placement;
	tag_block perception;
	tag_block look;
	tag_block movement;
	tag_block swarm;
	tag_block ready;
	tag_block engage;
	tag_block charge;
	tag_block evasion;
	tag_block cover;
	tag_block retreat;
	tag_block search;
	tag_block presearch;
	tag_block idle;
	tag_block vocalization;
	tag_block weapon;
	tag_block firing_pattern;
	tag_block grenades;
	tag_block vehicles;
};

/* ---------- prototypes */

extern enum_definition global_grenade_type_enum;


static char *format_attitude_properties_block(long tag_index, tag_block *block, long element_index, char *string, long string_size);
static bool character_vitality_properties_postprocess(long tag_index, character_vitality_properties *properties, bool for_editing);
static char *format_perception_properties_block(long tag_index, tag_block *block, long element_index, char *string, long string_size);
static bool character_look_properties_postprocess(long tag_index, character_look_properties *properties, bool for_editing);
static bool character_evasion_properties_postprocess(long tag_index, character_evasion_properties *properties, bool for_editing);
static bool character_presearch_properties_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool character_charge_properties_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool character_charge_properties_convert_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool character_charge_properties_convert_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static char *format_firing_pattern_block(long tag_index, tag_block *block, long element_index, char *string, long string_size);
static bool character_weapon_properties_postprocess(long tag_index, character_weapon_properties *properties, bool for_editing);
static bool character_weapon_properties_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool character_grenade_properties_postprocess(long tag_index, character_grenade_properties *properties, bool for_editing);
static bool character_vehicle_properties_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool character_definition_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool character_definition_convert_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool character_definition_postprocess(long tag_index, bool for_editing);

/* ---------- tag definitions */

TAG_FLAGS(character_unused_flags, 1)
{
	"Flag1"
};

GLOBAL_TAG_ENUM(actor_type_enum, 20)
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
	"combat_form",
	"infection_form",
	"carrier_form",
	"monitor",
	"sentinel",
	"none",
	"mounted_weapon",
	"brute",
	"prophet",
	"bugger",
	"juggernaut"
};

static TAG_REFERENCE_DEFINITION(character_backup_weapon_reference, WEAPON_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(character_weapon_melee_damage_reference, DAMAGE_EFFECT_DEFINITION_TAG);

TAG_BLOCK(character_variants_block, k_maximum_variants_per_model, sizeof(struct character_variant), NULL, NULL, NULL)
{
	{ _field_string_id, "variant name^" },
	{ _field_short_integer, "variant index*" },
	FIELD_PAD(2),
	{ _field_string_id, "variant designator*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_general_flags, 4)
{
	"swarm",
	"flying",
	"dual wields",
	"uses gravemind"
};

TAG_BLOCK(character_general_block, 1, sizeof(struct character_general_properties), NULL, NULL, NULL)
{
	{ _field_long_flags, "general flags", &character_general_flags },
	{ _field_enum, "type", &actor_type_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(100),
	{ _field_real, "scariness#the inherent scariness of the character" },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_placement_block, 1, sizeof(struct character_placement_properties), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_real, "few upgrade chance (easy)" },
	{ _field_real, "few upgrade chance (normal)" },
	{ _field_real, "few upgrade chance (heroic)" },
	{ _field_real, "few upgrade chance (legendary)" },
	{ _field_real, "normal upgrade chance (easy)" },
	{ _field_real, "normal upgrade chance (normal)" },
	{ _field_real, "normal upgrade chance (heroic)" },
	{ _field_real, "normal upgrade chance (legendary)" },
	{ _field_real, "many upgrade chance (easy)" },
	{ _field_real, "many upgrade chance (normal)" },
	{ _field_real, "many upgrade chance (heroic)" },
	{ _field_real, "many upgrade chance (legendary)" },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_vitality_flags, 1)
{
	"unused"
};

TAG_BLOCK(character_vitality_block, 1, sizeof(struct character_vitality_properties), character_vitality_properties_postprocess, NULL, NULL)
{
	{ _field_long_flags, "vitality flags", &character_vitality_flags },
	{ _field_real, "normal body vitality#maximum body vitality of our unit" },
	{ _field_real, "normal shield vitality#maximum shield vitality of our unit" },
	{ _field_real, "legendary body vitality#maximum body vitality of our unit (on legendary)" },
	{ _field_real, "legendary shield vitality#maximum shield vitality of our unit (on legendary)" },
	{ _field_real, "body recharge fraction#fraction of body health that can be regained after damage" },
	{ _field_real, "soft ping threshold (with shields)#damage necessary to trigger a soft ping when shields are up" },
	{ _field_real, "soft ping threshold (no shields)#damage necessary to trigger a soft ping when shields are down" },
	{ _field_real, "soft ping min interrupt time#minimum time before a soft ping can be interrupted" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "hard ping threshold (with shields)#damage necessary to trigger a hard ping when shields are up" },
	{ _field_real, "hard ping threshold (no shields)#damage necessary to trigger a hard ping when shields are down" },
	{ _field_real, "hard ping min interrupt time#minimum time before a hard ping can be interrupted" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "current damage decay delay#current damage begins to fall after a time delay has passed since last the damage" },
	{ _field_real, "current damage decay time#amount of time it would take for 100% current damage to decay to 0" },
	FIELD_USELESS_PAD(8),
	{ _field_real, "recent damage decay delay#recent damage begins to fall after a time delay has passed since last the damage" },
	{ _field_real, "recent damage decay time#amount of time it would take for 100% recent damage to decay to 0" },
	{ _field_real, "body recharge delay time#amount of time delay before a shield begins to recharge" },
	{ _field_real, "body recharge time#amount of time for shields to recharge completely" },
	{ _field_real, "shield recharge delay time#amount of time delay before a shield begins to recharge" },
	{ _field_real, "shield recharge time#amount of time for shields to recharge completely" },
	{ _field_real, "stun threshold#stun level that triggers the stunned state (currently, the 'stunned' behavior)" },
	{ _field_real_bounds, "stun time bounds:seconds" },
	FIELD_USELESS_PAD(16),
	{ _field_real, "extended shield damage threshold:%#Amount of shield damage sustained before it is considered 'extended'" },
	{ _field_real, "extended body damage threshold:%#Amount of body damage sustained before it is considered 'extended'" },
	FIELD_USELESS_PAD(16),
	{ _field_real, "suicide radius#when I die and explode, I damage stuff within this distance of me." },
	FIELD_SKIP(8),
	FIELD_TERMINATOR
};

TAG_BLOCK(character_perception_block, 4, sizeof(struct character_perception_properties), NULL, format_perception_properties_block, NULL)
{
	{ _field_long_flags, "perception flags", &character_unused_flags },
	{ _field_real, "max vision distance:world units#maximum range of sight" },
	{ _field_angle, "central vision angle:degrees#horizontal angle within which we see targets out to our maximum range" },
	{ _field_angle, "max vision angle:degrees#maximum horizontal angle within which we see targets at range" },
	FIELD_USELESS_PAD(4),
	{ _field_angle, "peripheral vision angle:degrees#maximum horizontal angle within which we can see targets out of the corner of our eye" },
	{ _field_real, "peripheral distance:world units#maximum range at which we can see targets our of the corner of our eye" },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(24),
	{ _field_real, "hearing distance:world units#maximum range at which sounds can be heard" },
	{ _field_real, "notice projectile chance:[0,1]#random chance of noticing a dangerous enemy projectile (e.g. grenade)" },
	{ _field_real, "notice vehicle chance:[0,1]#random chance of noticing a dangerous vehicle" },
	FIELD_USELESS_PAD(8),
	{ _field_real, "combat perception time:seconds#time required to acknowledge a visible enemy when we are already in combat or searching for them" },
	{ _field_real, "guard perception time:seconds#time required to acknowledge a visible enemy when we have been alerted" },
	{ _field_real, "non-combat perception time:seconds#time required to acknowledge a visible enemy when we are not alerted" },
	FIELD_USELESS_PAD(24),
	{ _field_real, "first ack. surprise distance:world units#If a new prop is acknowledged within the given distance, surprise is registerd" },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_look_block, 1, sizeof(struct character_look_properties), character_look_properties_postprocess, NULL, NULL)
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

TAG_FLAGS(character_movement_flags, 7)
{
	"danger crouch allow movement",
	"no side-step",
	"prefer to combar near friends",
	"hop (to cover path segements)",
	"perch",
	"has flying mode",
	"disallow crouch"
};

TAG_ENUM(character_obstacle_size_enum, 7)
{
	"none",
	"tiny",
	"small",
	"medium",
	"large",
	"huge",
	"immobile"
};

TAG_FLAGS(character_movement_hints_flags, 16)
{
	"vault step",
	"vault crouch",
	"",
	"",
	"",
	"mount step",
	"mount crouch",
	"mount stand",
	"",
	"",
	"",
	"hoist crouch",
	"hoist stand",
	"",
	"",
	""
};

GLOBAL_TAG_ENUM(character_jump_height_enum, 8)
{
	"NONE",
	"down",
	"step",
	"crouch",
	"stand",
	"storey",
	"tower",
	"infinite"
};

TAG_BLOCK(character_movement_block, 1, sizeof(struct character_movement_properties), NULL, NULL, NULL)
{
	{ _field_long_flags, "movement flags", &character_movement_flags },
	{ _field_real, "pathfinding radius" },
	{ _field_real, "destination radius" },
	FIELD_USELESS_PAD(20),
	{ _field_real, "dive grenade chance" },
	FIELD_USELESS_PAD(8),
	{ _field_enum, "obstacle leap min size", &character_obstacle_size_enum },
	{ _field_enum, "obstacle leap max size", &character_obstacle_size_enum },
	{ _field_enum, "obstacle ignore size", &character_obstacle_size_enum },
	{ _field_enum, "obstacle smashable size", &character_obstacle_size_enum },
	FIELD_PAD(2),
	{ _field_enum, "jump height", &character_jump_height_enum },
	{ _field_long_flags, "movement hints", &character_movement_hints_flags },
	{ _field_real, "throttle scale" },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_swarm_block, k_style_attitude_count, sizeof(struct character_swarm_properties), NULL, format_attitude_properties_block, NULL)
{
	FIELD_USELESS_PAD(48),
	{ _field_short_integer, "scatter killed count#After the given number of deaths, the swarm scatters" },
	FIELD_PAD(2),
	{ _field_real, "scatter radius#the distance from the target that the swarm scatters" },
	{ _field_real, "scatter time#amount of time to remain scattered" },
	FIELD_USELESS_PAD(16),
	{ _field_real, "hound min distance" },
	{ _field_real, "hound max distance" },
	FIELD_USELESS_PAD(16),
	{ _field_real, "perlin offset scale:[0-1]#amount of randomness added to creature's throttle" },
	{ _field_real_bounds, "offset period:s#how fast the creature changes random offset to throttle" },
	{ _field_real, "perlin idle movement threshold:[0-1]#a random offset lower then given threshold is made 0. (threshold of 1 = no movement)" },
	{ _field_real, "perlin combat movement threshold:[0-1]#a random offset lower then given threshold is made 0. (threshold of 1 = no movement)" },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_engage_flags, 3)
{
	"engage perch",
	"fight constant movement",
	"flight fight constant movement"
};

TAG_BLOCK(character_engage_block, k_style_attitude_count, sizeof(struct character_engage_properties), NULL, format_attitude_properties_block, NULL)
{
	{ _field_long_flags, "flags", &character_engage_flags },
	FIELD_USELESS_PAD(16),
	{ _field_real, "Crouch danger threshold#When danger rises above the threshold, the actor crouches" },
	{ _field_real, "Stand danger threshold#When danger drops below this threshold, the actor can stand again." },
	{ _field_real, "Fight danger move threshold#When danger goes above given level, this actor switches firing positions" },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_evasion_block, k_style_attitude_count, sizeof(struct character_evasion_properties), character_evasion_properties_postprocess, format_attitude_properties_block, NULL)
{
	FIELD_USELESS_PAD(4),
	{ _field_real, "Evasion danger threshold#Consider evading when immediate danger surpasses threshold" },
	{ _field_real, "Evasion delay timer#Wait at least this delay between evasions" },
	{ _field_real, "Evasion chance#If danger is above threshold, the chance that we will evade. Expressed as chance of evading within a 1 second time period" },
	{ _field_real, "Evasion proximity threshold#If target is within given proximity, possibly evade" },
	FIELD_USELESS_PAD(12),
	{ _field_real, "dive retreat chance#Chance of retreating (fleeing) after danger avoidance dive" },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_cover_block, k_style_attitude_count, sizeof(struct character_cover_properties), NULL, format_attitude_properties_block, NULL)
{
	{ _field_long_flags, "cover flags", &character_unused_flags },
	{ _field_real_bounds, "hide behind cover time:seconds#how long we stay behind cover after seeking cover" },
	FIELD_USELESS_PAD(4),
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
	{ _field_real, "Proximity self-preserve:wus#When the proximity_self_preservation impulse is enabled, triggers self-preservation when target within this distance" },
	{ _field_real, "Disallow cover distance:world units#Disallow covering from visible target under the given distance away" },
	FIELD_USELESS_PAD(16),
	{ _field_real, "proximity melee distance#When self preserving from a target less than given distance, causes melee attack (assuming proximity_melee_impulse is enabled)" },
	FIELD_USELESS_PAD(8),
	{ _field_real, "unreachable enemy danger threshold#When danger from an unreachable enemy surpasses threshold, actor cover (assuming unreachable_enemy_cover impulse is enabled)" },
	{ _field_real, "scary target threshold#When target is aware of me and surpasses the given scariness, self-preserve (scary_target_cover_impulse)" },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_search_flags, 2)
{
	"crouch on investigate",
	"walk on pursuit"
};

TAG_BLOCK(character_search_block, k_style_attitude_count, sizeof(struct character_search_properties), NULL, format_attitude_properties_block, NULL)
{
	{ _field_long_flags, "Search flags", &character_search_flags },
	FIELD_USELESS_PAD(24),
	{ _field_real_bounds, "search time" },
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("Uncover", ""),
	{ _field_real_bounds, "Uncover distance bounds#Distance of uncover point from target. Hard lower limit, soft upper limit." },
	FIELD_TERMINATOR
};

static tag_field presearch_fields_v1[] =
{
	{ _field_long_flags, "Pre-search flags", &character_unused_flags },
	FIELD_USELESS_PAD(24),
	{ _field_real_bounds, "Min/Max pre-search bounds#If the min presearch time expires and the target is (actually) outside the min-certainty radius, presearch turns off" },
	{ _field_real, "Min certainty radius" },
	{ _field_real, "Max uncover distance" },
	FIELD_TERMINATOR
};

static tag_field presearch_fields_v2[] =
{
	{ _field_long_flags, "Pre-search flags", &character_unused_flags },
	{ _field_real_bounds, "min presearch time:seconds#If the min presearch time expires and the target is (actually) outside the min-certainty radius, presearch turns off" },
	{ _field_real_bounds, "max presearch time:seconds#Presearch turns off after the given time" },
	{ _field_real, "Min certainty radius" },
	{ _field_real, "DEPRECATED" },
	{ _field_real_bounds, "min suppressing time#if the min suppressing time expires and the target is outside the min-certainty radius, suppressing fire turns off" },
	FIELD_TERMINATOR
};

static tag_field_set character_presearch_block_field_sets[] =
{
	TAG_FIELD_SET(presearch_fields_v1, 0, character_presearch_properties_convert_v1, sizeof(character_presearch_properties_v1)),
	TAG_FIELD_SET(presearch_fields_v2, 0, NULL, sizeof(struct character_presearch_properties))
};

static TAG_BLOCK_WITH_FIELD_SETS(character_presearch_block, "character_presearch_block", k_style_attitude_count, character_presearch_block_field_sets, NULL, format_attitude_properties_block, NULL, NULL);

TAG_FLAGS(character_retreat_flags, 2)
{
	"Zig-zag when fleeing",
	"Unused1"
};

TAG_BLOCK(character_retreat_block, k_style_attitude_count, sizeof(struct character_retreat_properties), NULL, format_attitude_properties_block, NULL)
{
	{ _field_long_flags, "Retreat flags", &character_retreat_flags },
	{ _field_real, "Shield threshold#When shield vitality drops below given amount, retreat is triggered by low_shield_retreat_impulse" },
	{ _field_real, "Scary target threshold#When confronting an enemy of over the given scariness, retreat is triggered by scary_target_retreat_impulse" },
	{ _field_real, "Danger threshold#When perceived danger rises above the given threshold, retreat is triggered by danger_retreat_impulse" },
	{ _field_real, "Proximity threshold#When enemy closer than given threshold, retreat is triggered by proximity_retreat_impulse" },
	FIELD_USELESS_PAD(16),
	{ _field_real_bounds, "min/max forced cower time bounds#actor cowers for at least the given amount of time" },
	{ _field_real_bounds, "min/max cower timeout bounds#actor times out of cower after the given amount of time" },
	FIELD_USELESS_PAD(12),
	{ _field_real, "proximity ambush threshold#If target reaches is within the given proximity, an ambush is triggered by the proximity ambush impulse" },
	{ _field_real, "awareness ambush threshold#If target is less than threshold (0-1) aware of me, an ambush is triggered by the vulnerable enemy ambush impulse" },
	FIELD_USELESS_PAD(24),
	{ _field_real, "leader dead retreat chance#If leader-dead-retreat-impulse is active, gives the chance that we will flee when our leader dies within 4 world units of us" },
	{ _field_real, "peer dead retreat chance#If peer-dead-retreat-impulse is active, gives the chance that we will flee when one of our peers (friend of the same race) dies within 4 world units of us" },
	{ _field_real, "second peer dead retreat chance#If peer-dead-retreat-impulse is active, gives the chance that we will flee when a second peer (friend of the same race) dies within 4 world units of us" },
	FIELD_USELESS_PAD(12),
	{ _field_angle, "zig-zag angle:degrees#The angle from the intended destination direction that a zig-zag will cause" },
	{ _field_real, "zig-zag period:seconds#How long it takes to zig left and then zag right." },
	FIELD_USELESS_PAD(8),
	{ _field_real, "retreat grenade chance#The likelihood of throwing down a grenade to cover our retreat" },
	{ _field_tag_reference, "backup weapon#If I want to flee and I don't have flee animations with my current weapon, throw it away and try a ...", &character_backup_weapon_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_charge_flags, 2)
{
	"offhand melee allowed",
	"berserk whenever charge"
};

static tag_field charge_fields_v1[] =
{
	{ _field_long_flags, "Charge flags", &character_unused_flags },
	{ _field_real, "melee attack range" },
	{ _field_real, "melee abort range" },
	{ _field_real, "melee attack timeout:seconds#Give up after given amount of time spent charging" },
	{ _field_real, "melee attack delay timer" },
	{ _field_real_bounds, "melee leap range" },
	{ _field_real, "melee leap velocity" },
	{ _field_real, "melee leap chance" },
	{ _field_real, "melee leap ballistic" },
	FIELD_TERMINATOR
};

static tag_field charge_fields_v2[] =
{
	{ _field_long_flags, "Charge flags", &character_unused_flags },
	{ _field_real, "melee consider range" },
	{ _field_real, "melee attack range" },
	{ _field_real, "melee abort range" },
	{ _field_real, "melee attack timeout:seconds#Give up after given amount of time spent charging" },
	{ _field_real, "melee attack delay timer" },
	{ _field_real_bounds, "melee leap range" },
	{ _field_real, "melee leap velocity" },
	{ _field_real, "melee leap chance" },
	{ _field_real, "melee leap ballistic" },
	FIELD_TERMINATOR
};

static tag_field charge_fields_v3[] =
{
	{ _field_long_flags, "Charge flags", &character_unused_flags },
	{ _field_real, "melee consider range" },
	{ _field_real, "melee attack range" },
	{ _field_real, "melee abort range" },
	{ _field_real, "melee attack timeout:seconds#Give up after given amount of time spent charging" },
	{ _field_real, "melee attack delay timer" },
	{ _field_real_bounds, "melee leap range" },
	{ _field_real, "ideal leap velocity" },
	{ _field_real, "max leap velocity" },
	{ _field_real, "melee leap chance" },
	{ _field_real, "melee leap ballistic" },
	FIELD_TERMINATOR
};

static tag_field charge_fields_v4[] =
{
	{ _field_long_flags, "Charge flags", &character_charge_flags },
	{ _field_real, "melee consider range" },
	{ _field_real, "melee chance#chance of initiating a melee within a 1 second period" },
	{ _field_real, "melee attack range" },
	{ _field_real, "melee abort range" },
	{ _field_real, "melee attack timeout:seconds#Give up after given amount of time spent charging" },
	{ _field_real, "melee attack delay timer:seconds#don't attempt again before given time since last melee" },
	{ _field_real_bounds, "melee leap range" },
	{ _field_real, "melee leap chance" },
	{ _field_real, "ideal leap velocity" },
	{ _field_real, "max leap velocity" },
	{ _field_real, "melee leap ballistic" },
	{ _field_real, "melee delay timer:seconds#time between melee leaps" },
	FIELD_USELESS_PAD(12),
	{ _field_tag_reference, "berserk weapon#when I berserk, I pull out a ...", &character_backup_weapon_reference },
	FIELD_TERMINATOR
};

static tag_field_set character_charge_block_field_sets[] =
{
	TAG_FIELD_SET(charge_fields_v1, 0, character_charge_properties_convert_v1, sizeof(character_charge_properties_v1)),
	TAG_FIELD_SET(charge_fields_v2, 0, character_charge_properties_convert_v2, sizeof(character_charge_properties_v2)),
	TAG_FIELD_SET(charge_fields_v3, 0, character_charge_properties_convert_v3, sizeof(character_charge_properties_v3)),
	TAG_FIELD_SET(charge_fields_v4, 0, NULL, sizeof(struct character_charge_properties))
};

static TAG_BLOCK_WITH_FIELD_SETS(character_charge_block, "character_charge_block", k_style_attitude_count, character_charge_block_field_sets, NULL, format_attitude_properties_block, NULL, NULL);

TAG_BLOCK(character_ready_block, k_style_attitude_count, sizeof(struct character_ready_properties), NULL, format_attitude_properties_block, NULL)
{
	{ _field_real_bounds, "ready time bounds#Character will pause for given time before engaging threat" },
	FIELD_TERMINATOR
};

static tag_reference_definition character_weapon_reference = { 2, WEAPON_DEFINITION_TAG };

TAG_ENUM(character_special_fire_mode_enum, 3)
{
	"none",
	"overcharge",
	"secondary trigger"
};

TAG_ENUM(character_special_fire_situation_enum, 4)
{
	"never",
	"enemy visible",
	"enemy out of sight",
	"strafing"
};

TAG_FLAGS(character_weapons_flags, 3)
{
	"bursting inhibits movement",
	"must crouch to shoot",
	"use extended safe-to-save range"
};

TAG_BLOCK(character_firing_pattern_block, 2, sizeof(struct character_firing_pattern), NULL, format_firing_pattern_block, NULL)
{
	{ _field_real, "rate of fire#how many times per second we pull the trigger (zero = continuously held down)" },
	{ _field_real, "target tracking:[0,1]#how well our bursts track moving targets. 0.0= fire at the position they were standing when we started the burst. 1.0= fire at current position" },
	{ _field_real, "target leading:[0,1]#how much we lead moving targets. 0.0= no prediction. 1.0= predict completely." },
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
	{ _field_real, "weapon damage modifier#what fraction of its normal damage our weapon inflicts (zero = no modifier)" },
	{ _field_angle, "projectile error:degrees#error added to every projectile we fire" },
	FIELD_USELESS_PAD(12),
	{ _field_angle, "burst angular velocity:degrees per second#the maximum rate at which we can sweep our fire (zero = unlimited)" },
	{ _field_angle, "maximum error angle:degrees#cap on the maximum angle by which we will miss target (restriction on burst origin radius" },
	FIELD_TERMINATOR
};

static tag_field weapon_fields_v1[] =
{
	{ _field_long_flags, "weapons flags", &character_weapons_flags },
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
	{ _field_real, "minimum firing range#weapon will not be fired at target closer than given distance" },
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
	FIELD_USELESS_PAD(4),
	{ _field_real, "special damage modifier:[0,1]#damage modifier for special weapon fire (applied in addition to the normal damage modifier. zero = no change)" },
	{ _field_angle, "special projectile error:degrees#projectile error angle for special weapon fire (applied in addition to the normal error)" },
	FIELD_EXPLANATION("special-case firing properties", ""),
	{ _field_real, "super-ballistic range#we try to aim our shots super-ballistically if target is outside this range (zero = never)" },
	{ _field_real, "bombardment range#we offset our burst targets randomly by this range when firing at non-visible enemies (zero = never)" },
	{ _field_enum, "special-fire mode#the type of special weapon fire that we can use", &character_special_fire_mode_enum },
	{ _field_enum, "special-fire situation#when we will decide to use our special weapon fire mode", &character_special_fire_situation_enum },
	{ _field_real, "special-fire chance:[0,1]#how likely we are to use our special weapon fire mode" },
	{ _field_real, "special-fire delay:seconds#how long we must wait between uses of our special weapon fire mode" },
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("Weapon drop when killed", ""),
	{ _field_real_bounds, "drop weapon loaded#amount of ammo loaded into the weapon that we drop (in fractions of a clip, e.g. 0.3 to 0.5)" },
	{ _field_short_integer_bounds, "drop weapon ammo#total number of rounds in the weapon that we drop (ignored for energy weapons)" },
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("Special Targeting", ""),
	{ _field_real, "Max special target distance:world units#Specific target regions on a vehicle or unit will be fired upon only under the given distance" },
	FIELD_EXPLANATION("Ballistic firing", ""),
	{ _field_real_bounds, "Ballistic firing bounds:world units#At the min range, the min ballistic fraction is used, at the max, the max ballistic fraction is used" },
	{ _field_real_bounds, "Ballistic fraction bounds:[0-1]#Controls speed and degree of arc. 0 = high, slow, 1 = low, fast" },
	FIELD_TERMINATOR
};

static tag_field weapon_fields_v2[] =
{
	{ _field_long_flags, "weapons flags", &character_weapons_flags },
	{ _field_tag_reference, "weapon^", &character_weapon_reference },
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("Combat ranges", ""),
	{ _field_real, "maximum firing range:world units#we can only fire our weapon at targets within this distance" },
	{ _field_real, "minimum firing range#weapon will not be fired at target closer than given distance" },
	{ _field_real_bounds, "normal combat range:world units" },
	{ _field_real, "bombardment range#we offset our burst targets randomly by this range when firing at non-visible enemies (zero = never)" },
	{ _field_real, "Max special target distance:world units#Specific target regions on a vehicle or unit will be fired upon only under the given distance" },
	{ _field_real_bounds, "timid combat range:world units" },
	{ _field_real_bounds, "aggressive combat range:world units" },
	FIELD_EXPLANATION("Ballistic Firing", ""),
	{ _field_real, "super-ballistic range#we try to aim our shots super-ballistically if target is outside this range (zero = never)" },
	{ _field_real_bounds, "Ballistic firing bounds:world units#At the min range, the min ballistic fraction is used, at the max, the max ballistic fraction is used" },
	{ _field_real_bounds, "Ballistic fraction bounds:[0-1]#Controls speed and degree of arc. 0 = high, slow, 1 = low, fast" },
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("Behavior", ""),
	{ _field_real_bounds, "first burst delay time:seconds" },
	{ _field_real, "surprise delay time:seconds" },
	{ _field_real, "surprise fire-wildly time:seconds" },
	{ _field_real, "death fire-wildly chance:[0,1]" },
	{ _field_real, "death fire-wildly time:seconds" },
	FIELD_USELESS_PAD(12),
	{ _field_real_vector3d, "custom stand gun offset#custom standing gun offset for overriding the default in the base actor" },
	{ _field_real_vector3d, "custom crouch gun offset#custom crouching gun offset for overriding the default in the base actor" },
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("special-case firing properties", ""),
	{ _field_enum, "special-fire mode#the type of special weapon fire that we can use", &character_special_fire_mode_enum },
	{ _field_enum, "special-fire situation#when we will decide to use our special weapon fire mode", &character_special_fire_situation_enum },
	{ _field_real, "special-fire chance:[0,1]#how likely we are to use our special weapon fire mode" },
	{ _field_real, "special-fire delay:seconds#how long we must wait between uses of our special weapon fire mode" },
	{ _field_real, "special damage modifier:[0,1]#damage modifier for special weapon fire (applied in addition to the normal damage modifier. zero = no change)" },
	{ _field_angle, "special projectile error:degrees#projectile error angle for special weapon fire (applied in addition to the normal error)" },
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("Weapon drop when killed", ""),
	{ _field_real_bounds, "drop weapon loaded#amount of ammo loaded into the weapon that we drop (in fractions of a clip, e.g. 0.3 to 0.5)" },
	{ _field_short_integer_bounds, "drop weapon ammo#total number of rounds in the weapon that we drop (ignored for energy weapons)" },
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("Accuracy", 
		"Parameters control how accuracy changes over the duration of a series of bursts\n"
		"Accuracy is an analog value between 0 and 1. At zero, the parameters of the first\n"
		"firing-pattern block is used. At 1, the parameters in the second block is used. In\n"
		"between, all the values are linearly interpolated"),
	{ _field_real_bounds, "normal accuracy bounds#Indicates starting and ending accuracies at normal difficulty" },
	{ _field_real, "normal accuracy time#The amount of time it takes the accuracy to go from starting to ending" },
	FIELD_USELESS_PAD(4),
	{ _field_real_bounds, "heroic accuracy bounds#Indicates starting and ending accuracies at heroic difficulty" },
	{ _field_real, "heroic accuracy time#The amount of time it takes the accuracy to go from starting to ending" },
	FIELD_USELESS_PAD(4),
	{ _field_real_bounds, "legendary accuracy bounds#Indicates starting and ending accuracies at legendary difficulty" },
	{ _field_real, "legendary accuracy time#The amount of time it takes the accuracy to go from starting to ending" },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(48),
	{ _field_block, "firing patterns", &character_firing_pattern_block },
	{ _field_tag_reference, "weapon melee damage", &character_weapon_melee_damage_reference },
	FIELD_TERMINATOR
};

static tag_field_set character_weapons_block_field_sets[] =
{
	TAG_FIELD_SET(weapon_fields_v1, 0, character_weapon_properties_convert_v1, sizeof(character_weapon_properties_v1)),
	TAG_FIELD_SET(weapon_fields_v2, 0, NULL, sizeof(struct character_weapon_properties))
};

static TAG_BLOCK_WITH_FIELD_SETS(character_weapons_block, "character_weapons_block", 100, character_weapons_block_field_sets, character_weapon_properties_postprocess, NULL, NULL, NULL);

TAG_BLOCK(character_firing_pattern_properties_block, 100, sizeof(struct character_firing_pattern_properties), NULL, NULL, NULL)
{
	{ _field_tag_reference, "weapon^", &character_weapon_reference },
	FIELD_USELESS_PAD(24),
	{ _field_block, "firing patterns", &character_firing_pattern_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(global_ai_grenade_type_enum, 3)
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

TAG_ENUM(character_grenade_stimulus_type_enum, 3)
{
	"never",
	"visible target",
	"seek cover"
};

TAG_BLOCK(character_grenades_block, 10, sizeof(struct character_grenade_properties), character_grenade_properties_postprocess, NULL, NULL)
{
	{ _field_long_flags, "grenades flags", &character_unused_flags },
	{ _field_enum, "grenade type#type of grenades that we throw^", &global_grenade_type_enum },
	{ _field_enum, "trajectory type#how we throw our grenades", &character_grenade_trajectory_type_enum },
	FIELD_PAD(2),
	{ _field_short_integer, "minimum enemy count#how many enemies must be within the radius of the grenade before we will consider throwing there" },
	{ _field_real, "enemy radius:world units#we consider enemies within this radius when determining where to throw" },
	{ _field_real, "grenade ideal velocity:world units per second#how fast we LIKE to throw our grenades" },
	{ _field_real, "grenade velocity:world units per second#the fastest we can possibly throw our grenades" },
	{ _field_real_bounds, "grenade ranges:world units#ranges within which we will consider throwing a grenade" },
	{ _field_real, "collateral damage radius:world units#we won't throw if there are friendlies around our target within this range" },
	{ _field_real_fraction, "grenade chance:[0,1]#how likely we are to throw a grenade in one second" },
	{ _field_real, "grenade throw delay:seconds#How long we have to wait after throwing a grenade before we can throw another one" },
	FIELD_USELESS_PAD(4),
	{ _field_real_fraction, "grenade uncover chance:[0,1]#how likely we are to throw a grenade to flush out a target in one second" },
	FIELD_USELESS_PAD(4),
	{ _field_real_fraction, "anti-vehicle grenade chance:[0,1]#how likely we are to throw a grenade against a vehicle" },
	FIELD_USELESS_PAD(4),
	FIELD_EXPLANATION("Grenade drop when killed", ""),
	{ _field_short_integer_bounds, "grenade count#number of grenades that we start with" },
	{ _field_real, "dont drop grenades chance:[0,1]#how likely we are not to drop any grenades when we die, even if we still have some" },
	FIELD_TERMINATOR
};

static tag_reference_definition character_vehicle_reference = { 2, UNIT_DEFINITION_TAG };

static TAG_REFERENCE_DEFINITION(character_style_reference, STYLE_DEFINITION_TAG);

TAG_FLAGS(character_vehicle_flags, 1)
{
	"passengers adopt original squad"
};

static tag_field vehicle_fields_v1[] =
{
	{ _field_tag_reference, "unit^", &character_vehicle_reference },
	{ _field_long_flags, "vehicle flags", &character_unused_flags },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("Pathfinding", ""),
	{ _field_real, "ai pathfinding radius:world units#(Ground vehicles)" },
	{ _field_real, "ai destination radius:world units#(All vehicles) Distance within which goal is considered reached" },
	{ _field_real, "ai deceleration distanceworld units#(All vehicles)Distance from goal at which AI starts to decelerate" },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("Turning", ""),
	{ _field_real, "ai turning radius#(Warthog, Pelican) Idealized average turning radius (should reflect actual vehicle physics)" },
	{ _field_real, "ai inner turning radius (< tr)#(Warthog-type) Idealized minimum turning radius (should reflect actual vehicle physics)" },
	{ _field_real, "ai ideal turning radius (> tr)#(Warthogs, ghosts) Ideal turning radius for rounding turns (barring obstacles, etc.)" },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("Steering", ""),
	{ _field_angle, "ai banshee steering maximum#(Banshee)" },
	{ _field_real, "ai max steering angle:degrees#(Warthog, ghosts, wraiths)Maximum steering angle from forward (ultimately controls turning speed)" },
	{ _field_real, "ai max steering delta: degrees#(pelicans, dropships, ghosts, wraiths)Maximum delta in steering angle from one tick to the next (ultimately controls turn acceleration)" },
	{ _field_real, "ai oversteering scale#(Warthog, ghosts, wraiths)" },
	{ _field_angle_bounds, "ai oversteering bounds#(Banshee) Angle to goal at which AI will oversteer" },
	{ _field_real, "ai sideslip distance#(Ghosts, Dropships) Distance within which Ai will strafe to target (as opposed to turning)" },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("Throttle", ""),
	{ _field_real, "ai throttle maximum:(0 - 1)#(All vehicles)" },
	{ _field_real, "ai goal min throttle scale#(Warthogs, Dropships, ghosts)scale on throttle when within 'ai deceleration distance' of goal (0...1)" },
	{ _field_real, "ai turn min throttle scale#(Warthogs, ghosts) Scale on throttle due to nearness to a turn (0...1)" },
	{ _field_real, "ai direction min throttle scale#(Warthogs, ghosts) Scale on throttle due to facing away from intended direction (0...1)" },
	{ _field_real, "ai acceleration scale:(0-1)#(warthogs, ghosts) The maximum allowable change in throttle between ticks" },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("Behavior", ""),
	{ _field_real, "ai charge repeat timeout#(All vehicles) Time delay between vehicle charges" },
	{ _field_real, "DEPRECATED (ai strafing abort range)#(All vehicles) Distance at which charge will be aborted" },
	{ _field_real, "ai avoidance distance:world units#(Banshee, Sentinels, Dropships) Look-ahead distance for obstacle avoidance" },
	{ _field_real, "ai charge look-ahead time#(All vehicles) In deciding when to abort vehicle charge, look ahead these many seconds to predict time of contact" },
	FIELD_USELESS_PAD(4),
	{ _field_angle, "ai allowable aim deviation angle" },
	FIELD_USELESS_PAD(12),
	{ _field_real, "ai cover min distance#(All vehicles) When executing vehicle-cover, minimum distance from the target to flee to" },
	{ _field_real, "ai cover time#(All vehicles) How long to stay away from the target" },
	FIELD_USELESS_PAD(20),
	{ _field_real, "ai charge consider distance#Consider charging the target when it is within this range (0 = infinite distance)" },
	{ _field_real, "ai charge abort distance#Abort the charge when the target get more than this far away (0 = never abort)" },
	FIELD_TERMINATOR
};

static tag_field vehicle_fields_v2[] =
{
	{ _field_tag_reference, "unit^", &character_vehicle_reference },
	{ _field_tag_reference, "style^", &character_style_reference },
	FIELD_USELESS_PAD(32),
	{ _field_long_flags, "vehicle flags", &character_vehicle_flags },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("Pathfinding", ""),
	{ _field_real, "ai pathfinding radius:world units#(Ground vehicles)" },
	{ _field_real, "ai destination radius:world units#(All vehicles) Distance within which goal is considered reached" },
	{ _field_real, "ai deceleration distanceworld units#(All vehicles)Distance from goal at which AI starts to decelerate" },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("Turning", ""),
	{ _field_real, "ai turning radius#(Warthog, Pelican, Ghost) Idealized average turning radius (should reflect actual vehicle physics)" },
	{ _field_real, "ai inner turning radius (< tr)#(Warthog-type) Idealized minimum turning radius (should reflect actual vehicle physics)" },
	{ _field_real, "ai ideal turning radius (> tr)#(Warthogs, ghosts) Ideal turning radius for rounding turns (barring obstacles, etc.)" },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("Steering", ""),
	{ _field_angle, "ai banshee steering maximum#(Banshee)" },
	{ _field_real, "ai max steering angle:degrees#(Warthog, ghosts, wraiths)Maximum steering angle from forward (ultimately controls turning speed)" },
	{ _field_real, "ai max steering delta: degrees#(pelicans, dropships, ghosts, wraiths)Maximum delta in steering angle from one tick to the next (ultimately controls turn acceleration)" },
	{ _field_real, "ai oversteering scale#(Warthog, ghosts, wraiths)" },
	{ _field_angle_bounds, "ai oversteering bounds#(Banshee) Angle to goal at which AI will oversteer" },
	{ _field_real, "ai sideslip distance#(Ghosts, Dropships) Distance within which Ai will strafe to target (as opposed to turning)" },
	{ _field_real, "ai avoidance distance:world units#(Banshee-style) Look-ahead distance for obstacle avoidance" },
	{ _field_real, "ai min urgency:[0-1]#(Banshees)The minimum urgency with which a turn can be made (urgency = percent of maximum steering delta)" },
	FIELD_USELESS_PAD(4),
	FIELD_EXPLANATION("Throttle", ""),
	{ _field_real, "ai throttle maximum:(0 - 1)#(All vehicles)" },
	{ _field_real, "ai goal min throttle scale#(Warthogs, Dropships, ghosts)scale on throttle when within 'ai deceleration distance' of goal (0...1)" },
	{ _field_real, "ai turn min throttle scale#(Warthogs, ghosts) Scale on throttle due to nearness to a turn (0...1)" },
	{ _field_real, "ai direction min throttle scale#(Warthogs, ghosts) Scale on throttle due to facing away from intended direction (0...1)" },
	{ _field_real, "ai acceleration scale:(0-1)#(warthogs, ghosts) The maximum allowable change in throttle between ticks" },
	{ _field_real, "ai throttle blend:(0-1)#(dropships, sentinels) The degree of throttle blending between one tick and the next (0 = no blending)" },
	{ _field_real, "theoretical max speed:wu/s#(dropships, warthogs, ghosts) About how fast I can go." },
	{ _field_real, "error scale#(dropships, warthogs) scale on the difference between desired and actual speed, applied to throttle" },
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("Combat", ""),
	{ _field_angle, "ai allowable aim deviation angle" },
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("Behavior", ""),
	{ _field_real, "ai charge tight angle distance#(All vehicles) The distance at which the tight angle criterion is used for deciding to vehicle charge" },
	{ _field_real, "ai charge tight angle:[0-1]#(All vehicles) Angle cosine within which the target must be when target is closer than tight angle distance in order to charge" },
	{ _field_real, "ai charge repeat timeout#(All vehicles) Time delay between vehicle charges" },
	{ _field_real, "ai charge look-ahead time#(All vehicles) In deciding when to abort vehicle charge, look ahead these many seconds to predict time of contact" },
	{ _field_real, "ai charge consider distance#Consider charging the target when it is within this range (0 = infinite distance)" },
	{ _field_real, "ai charge abort distance#Abort the charge when the target get more than this far away (0 = never abort)" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "vehicle ram timeout#The ram behavior stops after a maximum of the given number of seconds" },
	{ _field_real, "ram paralysis time#The ram behavior freezes the vehicle for a given number of seconds after performing the ram" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "ai cover damage threshold#(All vehicles) Trigger a cover when recent damage is above given threshold (damage_vehicle_cover impulse)" },
	{ _field_real, "ai cover min distance#(All vehicles) When executing vehicle-cover, minimum distance from the target to flee to" },
	{ _field_real, "ai cover time#(All vehicles) How long to stay away from the target" },
	{ _field_real, "ai cover min boost distance#(All vehicles) Boosting allowed when distance to cover destination is greater then this." },
	{ _field_real, "turtling recent damage threshold:%#If vehicle turtling behavior is enabled, turtling is initiated if 'recent damage' surpasses the given threshold" },
	{ _field_real, "turtling min time:seconds#If the vehicle turtling behavior is enabled, turtling occurs for at least the given time" },
	{ _field_real, "turtling timeout:seconds#The turtled state times out after the given number of seconds" },
	FIELD_USELESS_PAD(8),
	{ _field_enum, "obstacle ignore size", &character_obstacle_size_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set character_vehicle_block_field_sets[] =
{
	TAG_FIELD_SET(vehicle_fields_v1, 0, character_vehicle_properties_convert_v1, sizeof(character_vehicle_properties_v1)),
	TAG_FIELD_SET(vehicle_fields_v2, 0, NULL, sizeof(struct character_vehicle_properties))
};

static TAG_BLOCK_WITH_FIELD_SETS(character_vehicle_block, "character_vehicle_block", 100, character_vehicle_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(character_idle_block, k_style_attitude_count, sizeof(struct character_idle_properties), NULL, format_attitude_properties_block, NULL)
{
	FIELD_PAD(4),
	FIELD_USELESS_PAD(24),
	{ _field_real_bounds, "idle pose delay time:seconds#time range for delays between idle poses" },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_vocalization_block, 1, sizeof(struct character_vocalization_properties), NULL, NULL, NULL)
{
	{ _field_real, "look comment time:s#How long does the player look at an AI before the AI responds?" },
	{ _field_real, "look long comment time:s#How long does the player look at the AI before he responds with his 'long look' comment?" },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_boarding_flags, 1)
{
	"airborne boarding"
};

TAG_BLOCK(character_boarding_block, 1, sizeof(struct character_boarding_properties), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &character_boarding_flags },
	{ _field_real, "max distance:wus#maximum distance from entry point that we will consider boarding" },
	{ _field_real, "abort distance:wus#give up trying to get in boarding seat if entry point is further away than this" },
	FIELD_USELESS_PAD(12),
	{ _field_real, "max speed:wu/s#maximum speed at which we will consider boarding" },
	FIELD_TERMINATOR
};

TAG_BLOCK(character_boss_block, 1, sizeof(struct character_boss_properties), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	FIELD_USELESS_PAD(36),
	{ _field_real, "flurry damage threshold:[0..1]#when more than x damage is caused a juggernaut flurry is triggered" },
	{ _field_real, "flurry time:seconds#flurry lasts this long" },
	FIELD_TERMINATOR
};

TAG_FLAGS(character_flags, 1)
{
	"Flag1"
};

static TAG_REFERENCE_DEFINITION(character_parent_character_reference, CHARACTER_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(character_major_character_reference, CHARACTER_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(character_creature_reference, CREATURE_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(character_unit_reference, UNIT_DEFINITION_TAG);

static tag_field character_tag_v1[] =
{
	{ _field_long_flags, "Character flags", &character_flags },
	FIELD_USELESS_PAD(24),
	{ _field_tag_reference, "parent character", &character_parent_character_reference },
	{ _field_tag_reference, "unit", &character_unit_reference },
	{ _field_tag_reference, "style", &character_style_reference },
	FIELD_USELESS_PAD(16),
	{ _field_tag_reference, "major character", &character_major_character_reference },
	{ _field_string_id, "model variant" },
	FIELD_USELESS_PAD(76),
	{ _field_block, "general properties", &character_general_block },
	{ _field_block, "placement properties", &character_placement_block },
	{ _field_block, "vitality properties", &character_vitality_block },
	{ _field_block, "perception properties", &character_perception_block },
	{ _field_block, "retreat properties", &character_retreat_block },
	{ _field_block, "Look properties", &character_look_block },
	{ _field_block, "Movement properties", &character_movement_block },
	{ _field_block, "Engage properties", &character_engage_block },
	FIELD_EXPLANATION("Danger Values", "Danger values can be found in the ai-globals section of the globals tag."),
	{ _field_block, "Evasion properties", &character_evasion_block },
	{ _field_block, "Cover properties", &character_cover_block },
	{ _field_block, "search properties", &character_search_block },
	{ _field_block, "pre-search properties", &character_presearch_block },
	{ _field_block, "weapons properties", &character_weapons_block },
	FIELD_USELESS_PAD(24),
	{ _field_block, "grenades properties", &character_grenades_block },
	{ _field_block, "charge properties", &character_charge_block },
	{ _field_block, "ready properties", &character_ready_block },
	{ _field_block, "vehicle properties", &character_vehicle_block },
	{ _field_block, "idle properties", &character_idle_block },
	FIELD_TERMINATOR
};

static tag_field character_tag_v2[] =
{
	{ _field_long_flags, "Character flags", &character_flags },
	FIELD_USELESS_PAD(24),
	{ _field_tag_reference, "parent character", &character_parent_character_reference },
	{ _field_tag_reference, "unit", &character_unit_reference },
	{ _field_tag_reference, "style", &character_style_reference },
	FIELD_USELESS_PAD(16),
	{ _field_tag_reference, "major character", &character_major_character_reference },
	{ _field_string_id, "model variant" },
	{ _field_tag_reference, "creature#Creature reference for swarm characters ONLY", &character_creature_reference },
	FIELD_USELESS_PAD(32),
	{ _field_block, "general properties", &character_general_block },
	{ _field_block, "vitality properties", &character_vitality_block },
	{ _field_block, "placement properties", &character_placement_block },
	{ _field_block, "perception properties", &character_perception_block },
	{ _field_block, "look properties", &character_look_block },
	{ _field_block, "movement properties", &character_movement_block },
	{ _field_block, "swarm properties", &character_swarm_block },
	FIELD_USELESS_PAD(36),
	{ _field_block, "ready properties", &character_ready_block },
	{ _field_block, "engage properties", &character_engage_block },
	{ _field_block, "charge properties", &character_charge_block },
	FIELD_EXPLANATION("Danger Values", "Danger values can be found in the ai-globals section of the globals tag."),
	{ _field_block, "evasion properties", &character_evasion_block },
	{ _field_block, "cover properties", &character_cover_block },
	{ _field_block, "retreat properties", &character_retreat_block },
	{ _field_block, "search properties", &character_search_block },
	{ _field_block, "pre-search properties", &character_presearch_block },
	{ _field_block, "idle properties", &character_idle_block },
	{ _field_block, "vocalization properties", &character_vocalization_block },
	FIELD_USELESS_PAD(36),
	{ _field_block, "weapons properties", &character_weapons_block, 'sort' },
	{ _field_block, "firing pattern properties", &character_firing_pattern_properties_block, 'sort' },
	FIELD_USELESS_PAD(24),
	{ _field_block, "grenades properties", &character_grenades_block, 'sort' },
	FIELD_USELESS_PAD(24),
	{ _field_block, "vehicle properties", &character_vehicle_block, 'sort' },
	FIELD_TERMINATOR
};

static tag_field character_tag_v3[] =
{
	{ _field_long_flags, "Character flags", &character_flags },
	FIELD_USELESS_PAD(24),
	{ _field_tag_reference, "parent character", &character_parent_character_reference },
	{ _field_tag_reference, "unit", &character_unit_reference },
	{ _field_tag_reference, "creature#Creature reference for swarm characters ONLY", &character_creature_reference },
	{ _field_tag_reference, "style", &character_style_reference },
	FIELD_USELESS_PAD(16),
	{ _field_tag_reference, "major character", &character_major_character_reference },
	FIELD_USELESS_PAD(12),
	{ _field_block, "variants", &character_variants_block },
	FIELD_USELESS_PAD(36),
	{ _field_block, "general properties", &character_general_block },
	{ _field_block, "vitality properties", &character_vitality_block },
	{ _field_block, "placement properties", &character_placement_block },
	{ _field_block, "perception properties", &character_perception_block },
	{ _field_block, "look properties", &character_look_block },
	{ _field_block, "movement properties", &character_movement_block },
	{ _field_block, "swarm properties", &character_swarm_block },
	FIELD_USELESS_PAD(36),
	{ _field_block, "ready properties", &character_ready_block },
	{ _field_block, "engage properties", &character_engage_block },
	{ _field_block, "charge properties", &character_charge_block },
	FIELD_EXPLANATION("Danger Values", "Danger values can be found in the ai-globals section of the globals tag."),
	{ _field_block, "evasion properties", &character_evasion_block },
	{ _field_block, "cover properties", &character_cover_block },
	{ _field_block, "retreat properties", &character_retreat_block },
	{ _field_block, "search properties", &character_search_block },
	{ _field_block, "pre-search properties", &character_presearch_block },
	{ _field_block, "idle properties", &character_idle_block },
	{ _field_block, "vocalization properties", &character_vocalization_block },
	{ _field_block, "boarding properties", &character_boarding_block },
	FIELD_USELESS_PAD(12),
	{ _field_block, "boss properties", &character_boss_block },
	{ _field_block, "weapons properties", &character_weapons_block, 'sort' },
	{ _field_block, "firing pattern properties", &character_firing_pattern_properties_block, 'sort' },
	FIELD_USELESS_PAD(24),
	{ _field_block, "grenades properties", &character_grenades_block, 'sort' },
	FIELD_USELESS_PAD(24),
	{ _field_block, "vehicle properties", &character_vehicle_block, 'sort' },
	FIELD_TERMINATOR
};

static tag_field_set character_block_field_sets[] =
{
	TAG_FIELD_SET(character_tag_v1, 0, character_definition_convert_v1, sizeof(struct character_definition_v1)),
	TAG_FIELD_SET(character_tag_v2, 0, character_definition_convert_v2, sizeof(struct character_definition_v2)),
	TAG_FIELD_SET(character_tag_v3, 0, NULL, sizeof(struct character_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(character_block, "character", 1, character_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(character, CHARACTER_DEFINITION_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, character_definition_postprocess, character_block);

/* ---------- tag code */

static char *format_attitude_properties_block(
	long tag_index,
	tag_block *block,
	long element_index,
	char *string,
	long string_size)
{
	csstrnzcpy(string, global_attitude_names[element_index], string_size);

	return string;
}

/* the original function is not optimized */
#pragma optimize("", off)
static bool character_vitality_properties_postprocess(
	long tag_index,
	character_vitality_properties *properties,
	bool for_editing)
{
	if (properties->body_recharge_time > _real_epsilon)
	{
		properties->runtime_body_recharge_velocity = 1.0f / properties->body_recharge_time;
	}
	else
	{
		properties->runtime_body_recharge_velocity = 0.0f;
	}

	if (properties->shield_recharge_time > _real_epsilon)
	{
		properties->runtime_shield_recharge_velocity = 1.0f / properties->shield_recharge_time;
	}
	else
	{
		properties->runtime_shield_recharge_velocity = 1000.0f;
	}

	return true;
}
#pragma optimize("", on)

static char *format_perception_properties_block(
	long tag_index,
	tag_block *block,
	long element_index,
	char *string,
	long string_size)
{
	switch (element_index)
	{
	case _perception_mode_alert:
		csstrnzcpy(string, "infantry", string_size);
		break;
	case _perception_mode_vehicle:
		csstrnzcpy(string, "vehicle", string_size);
		break;
	case _perception_mode_focused:
		csstrnzcpy(string, "infantry fight", string_size);
		break;
	case _perception_mode_idle:
		csstrnzcpy(string, "infantry idle", string_size);
		break;
	default:
		match_assert(THIS_FILE, 277, false);
		break;
	}

	return string;
}

static bool character_look_properties_postprocess(
	long tag_index,
	character_look_properties *properties,
	bool for_editing)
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

static bool character_evasion_properties_postprocess(
	long tag_index,
	character_evasion_properties *properties,
	bool for_editing)
{
	if (!for_editing)
	{
		if (properties->evasion_chance > 1.0f)
		{
			properties->evasion_chance = 1.0f;
		}
	}

	return true;
}

static bool character_presearch_properties_convert_v1(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(character_presearch_properties_v1))
	{
		character_presearch_properties_v1 *old_properties = (character_presearch_properties_v1 *)old_elements;
		character_presearch_properties *new_properties = (character_presearch_properties *)new_elements;

		new_properties->flags = old_properties->flags;
		new_properties->min_presearch_time_min = old_properties->min_presearch_time;
		new_properties->min_presearch_time_max = old_properties->min_presearch_time;
		new_properties->max_presearch_time_min = old_properties->max_presearch_time;
		new_properties->max_presearch_time_max = old_properties->max_presearch_time;
		new_properties->min_certainty_radius = old_properties->min_certainty_radius;
		new_properties->deprecated_max_uncover_distance = old_properties->max_uncover_distance;
		new_properties->suppressing_fire_time_min = 2.0f;
		new_properties->suppressing_fire_time_max = 3.0f;

		return true;
	}

	match_assert(THIS_FILE, 702, 0);

	return false;
}

static bool character_charge_properties_convert_v1(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(character_charge_properties_v1))
	{
		character_charge_properties_v1 *old_properties = (character_charge_properties_v1 *)old_elements;
		character_charge_properties *new_properties = (character_charge_properties *)new_elements;

		new_properties->flags = old_properties->flags;
		new_properties->melee_consider_range = old_properties->melee_attack_range;
		new_properties->melee_attack_range = old_properties->melee_attack_range;
		new_properties->melee_abort_range = old_properties->melee_abort_range;
		new_properties->melee_attack_timer = old_properties->melee_attack_timer;
		new_properties->melee_attack_delay_timer = old_properties->melee_attack_delay_timer;
		new_properties->melee_leap_range_lower_bound = old_properties->melee_leap_range_lower_bound;
		new_properties->melee_leap_range_upper_bound = old_properties->melee_leap_range_upper_bound;
		new_properties->melee_leap_ideal_velocity = old_properties->melee_leap_velocity;
		new_properties->melee_leap_max_velocity = old_properties->melee_leap_velocity;
		new_properties->melee_leap_chance = old_properties->melee_leap_chance;
		new_properties->melee_leap_ballistic = old_properties->melee_leap_ballistic;
		new_properties->melee_chance = 1.0f;
		new_properties->melee_leap_delay_timer = old_properties->melee_attack_delay_timer;

		return true;
	}

	match_assert(THIS_FILE, 868, 0);

	return false;
}

static bool character_charge_properties_convert_v2(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	if (version == 1 && old_element_size == sizeof(character_charge_properties_v2))
	{
		character_charge_properties_v2 *old_properties = (character_charge_properties_v2 *)old_elements;
		character_charge_properties *new_properties = (character_charge_properties *)new_elements;

		new_properties->flags = old_properties->flags;
		new_properties->melee_consider_range = old_properties->melee_attack_range;
		new_properties->melee_attack_range = old_properties->melee_attack_range;
		new_properties->melee_abort_range = old_properties->melee_abort_range;
		new_properties->melee_attack_timer = old_properties->melee_attack_timer;
		new_properties->melee_attack_delay_timer = old_properties->melee_attack_delay_timer;
		new_properties->melee_leap_range_lower_bound = old_properties->melee_leap_range_lower_bound;
		new_properties->melee_leap_range_upper_bound = old_properties->melee_leap_range_upper_bound;
		new_properties->melee_leap_ideal_velocity = old_properties->melee_leap_velocity;
		new_properties->melee_leap_max_velocity = old_properties->melee_leap_velocity;
		new_properties->melee_leap_chance = old_properties->melee_leap_chance;
		new_properties->melee_leap_ballistic = old_properties->melee_leap_ballistic;
		new_properties->melee_chance = 1.0f;
		new_properties->melee_leap_delay_timer = old_properties->melee_attack_delay_timer;

		return true;
	}

	match_assert(THIS_FILE, 908, 0);

	return false;
}

static bool character_charge_properties_convert_v3(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	if (version == 2 && old_element_size == sizeof(character_charge_properties_v3))
	{
		character_charge_properties_v3 *old_properties = (character_charge_properties_v3 *)old_elements;
		character_charge_properties *new_properties = (character_charge_properties *)new_elements;

		new_properties->flags = old_properties->flags;
		new_properties->melee_consider_range = old_properties->melee_attack_range;
		new_properties->melee_chance = 1.0f;
		new_properties->melee_attack_range = old_properties->melee_attack_range;
		new_properties->melee_abort_range = old_properties->melee_abort_range;
		new_properties->melee_attack_timer = old_properties->melee_attack_timer;
		new_properties->melee_attack_delay_timer = old_properties->melee_attack_delay_timer;
		new_properties->melee_leap_range_lower_bound = old_properties->melee_leap_range_lower_bound;
		new_properties->melee_leap_range_upper_bound = old_properties->melee_leap_range_upper_bound;
		new_properties->melee_leap_chance = old_properties->melee_leap_chance;
		new_properties->melee_leap_ideal_velocity = old_properties->melee_leap_ideal_velocity;
		new_properties->melee_leap_max_velocity = old_properties->melee_leap_max_velocity;
		new_properties->melee_leap_ballistic = old_properties->melee_leap_ballistic;
		new_properties->melee_leap_delay_timer = old_properties->melee_attack_delay_timer;

		return true;
	}

	match_assert(THIS_FILE, 948, 0);

	return false;
}

static char *format_firing_pattern_block(
	long tag_index,
	tag_block *block,
	long element_index,
	char *string,
	long string_size)
{
	if (element_index == 0)
	{
		csstrnzcpy(string, "inaccurate", string_size);
	}
	else
	{
		csstrnzcpy(string, "really accurate", string_size);
	}

	return string;
}

static bool character_weapon_properties_postprocess(
	long tag_index,
	character_weapon_properties *properties,
	bool for_editing)
{
	if (!for_editing)
	{
		if (properties->normal_accuracy.accuracy_time <= 0.0f)
		{
			properties->normal_accuracy.accuracy_time = 0.333f;
		}

		if (properties->heroic_accuracy.accuracy_time <= 0.0f)
		{
			properties->heroic_accuracy.accuracy_time = 0.333f;
		}

		if (properties->legendary_accuracy.accuracy_time <= 0.0f)
		{
			properties->legendary_accuracy.accuracy_time = 0.333f;
		}
	}

	if (properties->timid_combat_range_lower_bound == 0.0f && properties->timid_combat_range_upper_bound == 0.0f)
	{
		properties->timid_combat_range_lower_bound = properties->normal_combat_range_lower_bound;
		properties->timid_combat_range_upper_bound = properties->normal_combat_range_upper_bound;
	}

	if (properties->aggressive_combat_range_lower_bound == 0.0f && properties->aggressive_combat_range_upper_bound == 0.0f)
	{
		properties->aggressive_combat_range_lower_bound = properties->normal_combat_range_lower_bound;
		properties->aggressive_combat_range_upper_bound = properties->normal_combat_range_upper_bound;
	}

	return true;
}

static bool character_weapon_properties_convert_v1(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(character_weapon_properties_v1))
	{
		character_weapon_properties_v1 *old_properties = (character_weapon_properties_v1 *)old_elements;
		character_weapon_properties *new_properties = (character_weapon_properties *)new_elements;
		character_firing_pattern *firing_pattern;

		tag_block_resize(&new_properties->firing_patterns_v2, 1);
		firing_pattern = TAG_BLOCK_GET_ELEMENT(&new_properties->firing_patterns_v2, 0, character_firing_pattern);

		new_properties->flags = old_properties->flags;
		reassign_tag_reference_and_memory(&new_properties->weapon, &old_properties->weapon);
		new_properties->maximum_firing_range = old_properties->maximum_firing_distance;
		new_properties->minimum_firing_range = old_properties->minimum_firing_range;
		new_properties->normal_combat_range_lower_bound = old_properties->desired_combat_range_lower_bound;
		new_properties->normal_combat_range_upper_bound = old_properties->desired_combat_range_upper_bound;
		new_properties->timid_combat_range_lower_bound = old_properties->desired_combat_range_lower_bound;
		new_properties->timid_combat_range_upper_bound = old_properties->desired_combat_range_upper_bound;
		new_properties->aggressive_combat_range_lower_bound = old_properties->desired_combat_range_lower_bound;
		new_properties->aggressive_combat_range_upper_bound = old_properties->desired_combat_range_upper_bound;
		new_properties->weapon_bombardment_range = old_properties->bombardment_range;
		new_properties->max_special_target_distance = old_properties->max_special_target_distance;
		new_properties->weapon_super_ballistic_range = old_properties->super_ballistic_range;
		new_properties->min_ballistic_range = old_properties->ballistic_firing_lower_bound;
		new_properties->max_ballistic_range = old_properties->ballistic_firing_upper_bound;
		new_properties->min_ballistic_fraction = old_properties->ballistic_fraction_lower_bound;
		new_properties->max_ballistic_fraction = old_properties->ballistic_fraction_upper_bound;
		new_properties->first_burst_delay_lower_bound = old_properties->first_burst_delay_time_lower_bound;
		new_properties->first_burst_delay_upper_bound = old_properties->first_burst_delay_time_upper_bound;
		new_properties->surprise_delay_time = old_properties->surprise_delay_time;
		new_properties->surprise_wildfire_time = old_properties->surprise_fire_wildly_time;
		new_properties->death_wildfire_chance = old_properties->death_fire_wildly_chance;
		new_properties->death_wildfire_time = old_properties->death_fire_wildly_time;
		new_properties->gun_offset_stand = old_properties->gun_offset_stand;
		new_properties->gun_offset_crouch = old_properties->gun_offset_crouch;
		new_properties->special_fire_mode = old_properties->special_fire_mode;
		new_properties->special_fire_situation = old_properties->special_fire_situation;
		new_properties->special_fire_chance = old_properties->special_fire_chance;
		new_properties->special_fire_delay = old_properties->special_fire_delay;
		new_properties->special_damage_modifier = old_properties->special_damage_modifier;
		new_properties->special_projectile_error = old_properties->special_projectile_error;
		new_properties->weapon_loaded_lower_bound = old_properties->drop_weapon_loaded_lower_bound;
		new_properties->weapon_loaded_upper_bound = old_properties->drop_weapon_loaded_upper_bound;
		new_properties->weapon_ammo_lower_bound = old_properties->drop_weapon_ammo_lower_bound;
		new_properties->weapon_ammo_upper_bound = old_properties->drop_weapon_ammo_upper_bound;

		firing_pattern->rate_of_fire = old_properties->rate_of_fire;
		firing_pattern->target_track_fraction = old_properties->target_tracking;
		firing_pattern->target_lead_fraction = old_properties->target_leading;
		firing_pattern->burst_origin_radius = old_properties->burst_origin_radius;
		firing_pattern->burst_origin_angle = old_properties->burst_origin_angle;
		firing_pattern->burst_return_length_lower_bound = old_properties->burst_return_length_lower_bound;
		firing_pattern->burst_return_length_upper_bound = old_properties->burst_return_length_upper_bound;
		firing_pattern->burst_return_angle = old_properties->burst_return_angle;
		firing_pattern->burst_duration_lower_bound = old_properties->burst_duration_lower_bound;
		firing_pattern->burst_duration_upper_bound = old_properties->burst_duration_upper_bound;
		firing_pattern->burst_separation_lower_bound = old_properties->burst_separation_lower_bound;
		firing_pattern->burst_separation_upper_bound = old_properties->burst_separation_upper_bound;
		firing_pattern->weapon_damage_modifier = old_properties->weapon_damage_modifier;
		firing_pattern->projectile_error_angle = old_properties->projectile_error;
		firing_pattern->burst_maximum_angular_velocity = old_properties->burst_angular_velocity;
		firing_pattern->burst_maximum_error_angle = _pi / 2.0f;

		return true;
	}

	match_assert(THIS_FILE, 1545, 0);

	return false;
}

static bool character_grenade_properties_postprocess(
	long tag_index,
	character_grenade_properties *properties,
	bool for_editing)
{
	if (!for_editing)
	{
		if (properties->grenade_ideal_velocity == 0.0f && properties->grenade_maximum_velocity > 0.0f)
		{
			properties->grenade_ideal_velocity = properties->grenade_maximum_velocity;
		}

		if (properties->throw_grenade_chance > 1.0f)
		{
			properties->throw_grenade_chance = 1.0f;
		}

		if (properties->grenade_uncover_chance > 1.0f)
		{
			properties->grenade_uncover_chance = 1.0f;
		}

		if (properties->anti_vehicle_grenade_chance > 1.0f)
		{
			properties->anti_vehicle_grenade_chance = 1.0f;
		}
	}

	return true;
}

static bool character_vehicle_properties_convert_v1(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(character_vehicle_properties_v1))
	{
		character_vehicle_properties_v1 *old_properties = (character_vehicle_properties_v1 *)old_elements;
		character_vehicle_properties *new_properties = (character_vehicle_properties *)new_elements;

		new_properties->unit = old_properties->unit;
		new_properties->flags = old_properties->flags;
		new_properties->ai_pathfinding_radius = old_properties->ai_pathfinding_radius;
		new_properties->ai_destination_radius = old_properties->ai_destination_radius;
		new_properties->ai_decel_distance = old_properties->ai_decel_distance;
		new_properties->ai_turning_radius = old_properties->ai_turning_radius;
		new_properties->ai_inner_turning_radius = old_properties->ai_inner_turning_radius;
		new_properties->ai_ideal_turning_radius = old_properties->ai_ideal_turning_radius;
		new_properties->ai_steering_max_angle = old_properties->ai_banshee_steering_maximum;
		new_properties->ai_max_steering_trigger_angle = old_properties->ai_max_steering_angle;
		new_properties->ai_max_angle_delta = old_properties->ai_max_steering_delta;
		new_properties->ai_oversteer_scale = old_properties->ai_oversteering_scale;
		new_properties->ai_oversteer_angle_lower_bound = old_properties->ai_oversteering_lower_bound;
		new_properties->ai_oversteer_angle_upper_bound = old_properties->ai_oversteering_upper_bound;
		new_properties->ai_sideslip_distance = old_properties->ai_sideslip_distance;
		new_properties->ai_avoidance_distance = old_properties->ai_avoidance_distance;
		new_properties->ai_max_throttle = old_properties->ai_throttle_maximum;
		new_properties->ai_min_throttle_scale_goal = old_properties->ai_goal_min_throttle_scale;
		new_properties->ai_min_throttle_scale_turn = old_properties->ai_turn_min_throttle_scale;
		new_properties->ai_min_throttle_scale_direction = old_properties->ai_direction_min_throttle_scale;
		new_properties->ai_acceleration_scale = old_properties->ai_acceleration_scale;
		new_properties->ai_aim_deviation_yaw = old_properties->ai_allowable_aim_deviation_angle;
		new_properties->ai_charge_repeat_time = old_properties->ai_charge_repeat_timeout;
		new_properties->ai_charge_look_ahead_time = old_properties->ai_charge_look_ahead_time;
		new_properties->charge_distance = old_properties->ai_charge_consider_distance;
		new_properties->charge_abort_distance = old_properties->ai_charge_abort_distance;
		new_properties->ai_cover_min_distance = old_properties->ai_cover_min_distance;
		new_properties->ai_cover_time = old_properties->ai_cover_time;

		return true;
	}

	match_assert(THIS_FILE, 1780, 0);

	return false;
}

static bool character_definition_convert_v1(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	match_assert(THIS_FILE, 2277, old_count==new_count);
	match_assert(THIS_FILE, 2278, old_count==1);

	if (version != 0)
	{
		match_halt(THIS_FILE, 2282);

		return false;
	}

	if (old_element_size != sizeof(character_definition_v1))
	{
		match_halt(THIS_FILE, 2288);

		return false;
	}

	if (new_element_size != sizeof(struct character_definition))
	{
		match_halt(THIS_FILE, 2294);

		return false;
	}

	character_definition_v1 *old_definition = (character_definition_v1 *)old_elements;
	struct character_definition *new_definition = (struct character_definition *)new_elements;

	new_definition->flags = old_definition->flags;
	reassign_tag_reference_and_memory(&new_definition->parent_reference, &old_definition->parent_reference);
	reassign_tag_reference_and_memory(&new_definition->unit_reference, &old_definition->unit_reference);
	reassign_tag_reference_and_memory(&new_definition->style_reference, &old_definition->style_reference);
	reassign_tag_reference_and_memory(&new_definition->major_character_reference, &old_definition->major_character_reference);

	if (old_definition->model_variant != _string_id_empty_string)
	{
		long variant_index = tag_block_add_element(&new_definition->variants);

		if (variant_index != NONE)
		{
			character_variant *variant = TAG_BLOCK_GET_ELEMENT(&new_definition->variants, variant_index, character_variant);

			variant->variant_name = old_definition->model_variant;
		}
	}

	tag_block_move(&new_definition->general, &old_definition->general);
	tag_block_move(&new_definition->vitality, &old_definition->vitality);
	tag_block_move(&new_definition->placement, &old_definition->placement);
	tag_block_move(&new_definition->perception, &old_definition->perception);
	tag_block_move(&new_definition->look, &old_definition->look);
	tag_block_move(&new_definition->movement, &old_definition->movement);
	tag_block_move(&new_definition->ready, &old_definition->ready);
	tag_block_move(&new_definition->engage, &old_definition->engage);
	tag_block_move(&new_definition->charge, &old_definition->charge);
	tag_block_move(&new_definition->evasion, &old_definition->evasion);
	tag_block_move(&new_definition->cover, &old_definition->cover);
	tag_block_move(&new_definition->retreat, &old_definition->retreat);
	tag_block_move(&new_definition->search, &old_definition->search);
	tag_block_move(&new_definition->presearch, &old_definition->presearch);
	tag_block_move(&new_definition->idle, &old_definition->idle);
	tag_block_move(&new_definition->weapon, &old_definition->weapon);
	tag_block_move(&new_definition->grenades, &old_definition->grenades);
	tag_block_move(&new_definition->vehicles, &old_definition->vehicles);

	tag_block_resize(&new_definition->firing_pattern, new_definition->weapon.count);

	for (short weapon_index = 0; weapon_index < new_definition->firing_pattern.count; weapon_index++)
	{
		character_firing_pattern_properties *firing_pattern = TAG_BLOCK_GET_ELEMENT(&new_definition->firing_pattern, weapon_index, character_firing_pattern_properties);
		character_weapon_properties *weapon = TAG_BLOCK_GET_ELEMENT(&new_definition->weapon, weapon_index, character_weapon_properties);

		destroy_tag_reference(&firing_pattern->weapon);
		csmemcpy(&firing_pattern->weapon, &weapon->weapon, sizeof(tag_reference));
		tag_block_move(&firing_pattern->firing_patterns, &weapon->firing_patterns_v2);
	}

	return true;
}

static bool character_definition_convert_v2(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	match_assert(THIS_FILE, 2366, old_count==new_count);
	match_assert(THIS_FILE, 2367, old_count==1);

	if (version != 1)
	{
		match_halt(THIS_FILE, 2371);

		return false;
	}

	if (old_element_size != sizeof(character_definition_v2))
	{
		match_halt(THIS_FILE, 2377);

		return false;
	}

	if (new_element_size != sizeof(struct character_definition))
	{
		match_halt(THIS_FILE, 2383);

		return false;
	}

	character_definition_v2 *old_definition = (character_definition_v2 *)old_elements;
	struct character_definition *new_definition = (struct character_definition *)new_elements;

	new_definition->flags = old_definition->flags;
	reassign_tag_reference_and_memory(&new_definition->parent_reference, &old_definition->parent_reference);
	reassign_tag_reference_and_memory(&new_definition->unit_reference, &old_definition->unit_reference);
	reassign_tag_reference_and_memory(&new_definition->creature_reference, &old_definition->creature_reference);
	reassign_tag_reference_and_memory(&new_definition->style_reference, &old_definition->style_reference);
	reassign_tag_reference_and_memory(&new_definition->major_character_reference, &old_definition->major_character_reference);

	if (old_definition->model_variant != _string_id_empty_string)
	{
		long variant_index = tag_block_add_element(&new_definition->variants);

		if (variant_index != NONE)
		{
			character_variant *variant = TAG_BLOCK_GET_ELEMENT(&new_definition->variants, variant_index, character_variant);

			variant->variant_name = old_definition->model_variant;
		}
	}

	tag_block_move(&new_definition->general, &old_definition->general);
	tag_block_move(&new_definition->vitality, &old_definition->vitality);
	tag_block_move(&new_definition->placement, &old_definition->placement);
	tag_block_move(&new_definition->perception, &old_definition->perception);
	tag_block_move(&new_definition->look, &old_definition->look);
	tag_block_move(&new_definition->movement, &old_definition->movement);
	tag_block_move(&new_definition->swarm, &old_definition->swarm);
	tag_block_move(&new_definition->ready, &old_definition->ready);
	tag_block_move(&new_definition->engage, &old_definition->engage);
	tag_block_move(&new_definition->charge, &old_definition->charge);
	tag_block_move(&new_definition->evasion, &old_definition->evasion);
	tag_block_move(&new_definition->cover, &old_definition->cover);
	tag_block_move(&new_definition->retreat, &old_definition->retreat);
	tag_block_move(&new_definition->search, &old_definition->search);
	tag_block_move(&new_definition->presearch, &old_definition->presearch);
	tag_block_move(&new_definition->idle, &old_definition->idle);
	tag_block_move(&new_definition->vocalization, &old_definition->vocalization);
	tag_block_move(&new_definition->weapon, &old_definition->weapon);
	tag_block_move(&new_definition->firing_pattern, &old_definition->firing_pattern);
	tag_block_move(&new_definition->grenades, &old_definition->grenades);
	tag_block_move(&new_definition->vehicles, &old_definition->vehicles);

	return true;
}

bool character_definition_resolve_references(long tag_index)
{
	struct character_definition *definition = character_definition_get(tag_index);

	for (short vehicle_index = 0; vehicle_index < definition->vehicles.count; vehicle_index++)
	{
		character_vehicle_properties *vehicle = TAG_BLOCK_GET_ELEMENT(&definition->vehicles, vehicle_index, character_vehicle_properties);

		vehicle->unit.index = tag_loaded(VEHICLE_DEFINITION_TAG, vehicle->unit.name);

		if (vehicle->unit.index == NONE)
		{
			vehicle->unit.index = tag_loaded(BIPED_DEFINITION_TAG, vehicle->unit.name);
		}
	}

	for (short weapon_index = 0; weapon_index < definition->weapon.count; weapon_index++)
	{
		character_weapon_properties *weapon = TAG_BLOCK_GET_ELEMENT(&definition->weapon, weapon_index, character_weapon_properties);

		weapon->weapon.index = tag_loaded(WEAPON_DEFINITION_TAG, weapon->weapon.name);
	}

	for (short firing_pattern_index = 0; firing_pattern_index < definition->firing_pattern.count; firing_pattern_index++)
	{
		character_firing_pattern_properties *firing_pattern = TAG_BLOCK_GET_ELEMENT(&definition->firing_pattern, firing_pattern_index, character_firing_pattern_properties);

		firing_pattern->weapon.index = tag_loaded(WEAPON_DEFINITION_TAG, firing_pattern->weapon.name);
	}

	return true;
}

static bool character_definition_postprocess(
	long tag_index,
	bool for_editing)
{
	struct character_definition *definition = character_definition_get(tag_index);

	character_definition_resolve_references(tag_index);

	if (definition->variants.count > 0)
	{
		s_model_definition *model_definition = NULL;
		long model_definition_index = NONE;

		if (definition->unit_reference.index != NONE)
		{
			model_definition_index = unit_definition_get(definition->unit_reference.index)->object.model.index;
		}
		else if (definition->creature_reference.index != NONE)
		{
			model_definition_index = creature_definition_get(definition->creature_reference.index)->object.model.index;
		}

		if (model_definition_index != NONE)
		{
			model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, model_definition_index);
		}

		for (short variant_index = 0; variant_index < definition->variants.count; variant_index++)
		{
			character_variant *variant = TAG_BLOCK_GET_ELEMENT(&definition->variants, variant_index, character_variant);

			variant->variant_index = NONE;
			variant->dialogue_variant = _string_id_empty_string;

			if (model_definition != NULL)
			{
				for (short model_variant_index = 0; model_variant_index < model_definition->variants.count; model_variant_index++)
				{
					s_model_variant *model_variant = TAG_BLOCK_GET_ELEMENT(&model_definition->variants, model_variant_index, s_model_variant);

					if (model_variant->name == variant->variant_name)
					{
						variant->variant_index = model_variant_index;

						if (model_variant->dialogue.index != NONE)
						{
							variant->dialogue_variant = dialogue_definition_get(model_variant->dialogue.index)->designator;
						}
						break;
					}
				}
			}
		}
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
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->general.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->general, 0, character_general_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_placement_properties *character_definition_placement_properties_get(long character_definition_index)
{
	character_placement_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->placement.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->placement, 0, character_placement_properties);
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
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->vitality.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->vitality, 0, character_vitality_properties);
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
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->movement.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->movement, 0, character_movement_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_vocalization_properties *character_definition_vocalization_properties_get(long character_definition_index)
{
	character_vocalization_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->vocalization.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->vocalization, 0, character_vocalization_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_boarding_properties *character_definition_boarding_properties_get(long character_definition_index)
{
	character_boarding_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->boarding.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->boarding, 0, character_boarding_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_boss_properties *character_definition_boss_properties_get(long character_definition_index)
{
	character_boss_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->boss.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->boss, 0, character_boss_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_swarm_properties *character_definition_swarm_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_swarm_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->swarm_attitude != 0)
			{
				attitude = style->swarm_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->swarm.count > 0)
		{
			if (attitude < character_definition->swarm.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->swarm, attitude, character_swarm_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->swarm, 0, character_swarm_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_engage_properties *character_definition_engage_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_engage_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->engage_attitude != 0)
			{
				attitude = style->engage_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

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

character_evasion_properties *character_definition_evasion_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_evasion_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->evasion_attitude != 0)
			{
				attitude = style->evasion_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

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

character_cover_properties *character_definition_cover_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_cover_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->cover_attitude != 0)
			{
				attitude = style->cover_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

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

character_search_properties *character_definition_search_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_search_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->search_attitude != 0)
			{
				attitude = style->search_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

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

character_presearch_properties *character_definition_presearch_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_presearch_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->presearch_attitude != 0)
			{
				attitude = style->presearch_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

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

character_retreat_properties *character_definition_retreat_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_retreat_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->retreat_attitude != 0)
			{
				attitude = style->retreat_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->retreat.count > 0)
		{
			if (attitude < character_definition->retreat.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->retreat, attitude, character_retreat_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->retreat, 0, character_retreat_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_charge_properties *character_definition_charge_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_charge_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->charge_attitude != 0)
			{
				attitude = style->charge_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->charge.count > 0)
		{
			if (attitude < character_definition->charge.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->charge, attitude, character_charge_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->charge, 0, character_charge_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_ready_properties *character_definition_ready_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_ready_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->ready_attitude != 0)
			{
				attitude = style->ready_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->ready.count > 0)
		{
			if (attitude < character_definition->ready.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->ready, attitude, character_ready_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->ready, 0, character_ready_properties);
			}
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_idle_properties *character_definition_idle_multi_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_idle_properties *result = NULL;

	while (character_definition_index != NONE)
	{
		short attitude = 0;
		style_definition *style = actor_get_style(actor_index);

		if (style != NULL)
		{
			if (style->idle_attitude != 0)
			{
				attitude = style->idle_attitude - 1;
			}
			else
			{
				attitude = style->attitude;
			}
		}

		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->idle.count > 0)
		{
			if (attitude < character_definition->idle.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->idle, attitude, character_idle_properties);
			}
			else
			{
				result = TAG_BLOCK_GET_ELEMENT(&character_definition->idle, 0, character_idle_properties);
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
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->look.count > 0)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->look, 0, character_look_properties);
			break;
		}

		character_definition_index = character_definition->parent_reference.index;
	}

	return result;
}

character_perception_properties *actor_perception_properties_get(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	character_perception_properties *result = NULL;

	while (character_definition_index != NONE && result == NULL)
	{
		struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		if (character_definition->perception.count > _perception_mode_vehicle && actor->input.root_vehicle_index != NONE)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->perception, _perception_mode_vehicle, character_perception_properties);
			break;
		}
		else if (character_definition->perception.count > _perception_mode_focused && actor->state.combat_status >= _actor_combat_status_uninspected)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->perception, _perception_mode_focused, character_perception_properties);
			break;
		}
		else if (character_definition->perception.count > _perception_mode_idle && actor->state.combat_status <= _actor_combat_status_idle)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->perception, _perception_mode_idle, character_perception_properties);
			break;
		}
		else if (character_definition->perception.count > _perception_mode_alert)
		{
			result = TAG_BLOCK_GET_ELEMENT(&character_definition->perception, _perception_mode_alert, character_perception_properties);
			break;
		}
		else
		{
			character_definition_index = character_definition->parent_reference.index;
		}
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

character_weapon_properties *character_weapon_properties_get(
	long actor_index,
	long weapon_definition_index)
{
	character_weapon_properties *result = NULL;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	struct character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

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

character_firing_pattern_properties *actor_firing_pattern_properties_get(long actor_index)
{
	character_firing_pattern_properties *result = NULL;
	long weapon_index = actor_get_weapon(actor_index);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = (weapon_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
		long weapon_definition_index = weapon->definition_index;
		result = character_firing_pattern_properties_get(actor_index, weapon_definition_index);
	}

	return result;
}

character_firing_pattern_properties *character_firing_pattern_properties_get(
	long actor_index,
	long weapon_definition_index)
{
	character_firing_pattern_properties *result = NULL;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	struct character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		for (short firing_pattern_index = 0; firing_pattern_index < character_definition->firing_pattern.count; firing_pattern_index++)
		{
			character_firing_pattern_properties *firing_properties = TAG_BLOCK_GET_ELEMENT(&character_definition->firing_pattern, firing_pattern_index, character_firing_pattern_properties);

			if (firing_properties->weapon.index == weapon_definition_index)
			{
				result = firing_properties;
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
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->meta.unit_index != NONE)
	{
		short grenade_type = unit_get_current_grenade_type(actor->meta.unit_index);

		if (grenade_type != NONE)
		{
			result = character_grenade_properties_get(actor->meta.character_definition_index, grenade_type);
		}
	}

	return result;
}

character_grenade_properties *character_grenade_properties_get(
	long character_definition_index,
	short type)
{
	character_grenade_properties *result = NULL;
	struct character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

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

character_vehicle_properties *character_vehicle_properties_get(
	long actor_index,
	long unit_definition_index)
{
	character_vehicle_properties *result = NULL;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long character_definition_index = actor->meta.character_definition_index;
	struct character_definition *character_definition = NULL;

	while (character_definition_index != NONE)
	{
		character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);

		for (short vehicle_block_index = 0; vehicle_block_index < character_definition->vehicles.count; vehicle_block_index++)
		{
			character_vehicle_properties *vehicle_properties = TAG_BLOCK_GET_ELEMENT(&character_definition->vehicles, vehicle_block_index, character_vehicle_properties);

			if (vehicle_properties->unit.index == unit_definition_index)
			{
				result = vehicle_properties;
				goto done;
			}
		}

		character_definition_index = character_definition->parent_reference.index;
	}

done:
	return result;
}
