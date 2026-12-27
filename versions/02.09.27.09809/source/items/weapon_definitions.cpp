/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_scenario_definitions.h"
#include "cache/predicted_resources.h"
#include "effects/effect_definitions.h"
#include "interface/new_hud_definitions.h"
#include "items/equipment.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\items\\weapon_definitions.cpp"

#define DEFAULT_DAMAGE_PYRAMID_SIZE 0.2f
#define DEFAULT_DAMAGE_PYRAMID_DEPTH 0.8f

enum
{
	MAXIMUM_NUMBER_OF_MAGAZINE_OBJECTS_PER_MAGAZINE = 8
};

/* ---------- macros */

/* what to add every second to get from 0 to 1 in this time */
#define TIME_TO_RATE(time) ((time) > _real_epsilon ? 1.0f / (time) : 1000.0f)

/* ---------- types */

/* the elements of older files */

struct weapon_ammunition_object_v1
{
	short rounds;
	word unused[5];
	tag_reference object;
};

struct weapon_magazine_definition_v1
{
	unsigned long flags;
	short rounds_recharged_per_second;
	short rounds_total_initial;
	short rounds_total_maximum;
	short rounds_loaded_maximum;
	short rounds_unused[4];
	real reload_time;
	short rounds_reloaded;
	short pad;
	real chamber_time;
	weapon_magazine_interface_definition interface_definition;
	tag_reference reloading_effect;
	tag_reference chambering_effect;
	long unused[3];
	tag_block ammunition_objects;                   /* weapon_ammunition_object */
};

struct barrel_firing_effect_v1
{
	short shots_lower_bound;
	short shots_upper_bound;
	long unused[8];
	tag_reference effects[k_weapon_barrel_effect_count];
	tag_reference damage_effects[k_weapon_barrel_effect_count];
};

struct weapon_barrel_definition_v1
{
	c_flags_no_init<e_weapon_barrel_definition_flags, unsigned long, k_weapon_barrel_flags_count> flags;
	real initial_rate_of_fire;
	real final_rate_of_fire;
	real rate_of_fire_acceleration_time;
	real rate_of_fire_deceleration_time;
	real blurred_rate_of_fire;
	short minimum_shots_per_fire;
	short maximum_shots_per_fire;
	real fire_recovery_time;
	real soft_recovery_fraction;
	short magazine_index;
	short rounds_per_shot;
	short minimum_rounds_loaded_per_shot;
	short rounds_between_tracers;
	string_id barrel_marker_name;
	short pad;
	short firing_noise;
	long unused0[2];
	real error_acceleration_time;
	real error_deceleration_time;
	real damage_error_lower_bound;
	real damage_error_upper_bound;
	real dual_error_acceleration_time;
	real dual_error_deceleration_time;
	real runtime_dual_error_acceleration_rate;
	real runtime_dual_error_deceleration_rate;
	real projectile_dual_error_inner_cone_angle;
	real projectile_dual_error_angle_lower_bound;
	real projectile_dual_error_angle_upper_bound;
	real dual_weapon_damage_scale;
	long unused1[5];
	short projectile_distribution_function;
	short projectiles_per_shot;
	real projectile_distribution_angle;
	long unused2;
	real projectile_error_inner_cone_angle;
	real projectile_error_angle_lower_bound;
	real projectile_error_angle_upper_bound;
	real_point3d first_person_weapon_offset;
	byte damage_effect_reporting_type;
	byte projectile_unused[3];
	tag_reference projectile;
	tag_reference damage_effect;
	real ejection_port_recovery_time;
	real illumination_recovery_time;
	long unused3[3];
	real heat_generated_per_round;
	real age_generated_per_round;
	long unused4;
	real overloading_time;
	long unused5[2];
	real initial_angle_change_per_shot;
	real final_angle_change_per_shot;
	real angle_change_acceleration_time;
	real angle_change_deceleration_time;
	short angle_change_function;
	short unused6;
	real runtime_angle_change_acceleration_rate;
	real runtime_angle_change_deceleration_rate;
	short barrel_prediction_type;
	short unused7;
	real runtime_illumination_recovery_rate;
	real runtime_ejection_port_recovery_rate;
	real runtime_rate_of_fire_acceleration_rate;
	real runtime_rate_of_fire_deceleration_rate;
	real runtime_error_acceleration_rate;
	real runtime_error_deceleration_rate;
	tag_block firing_effects;                       /* barrel_firing_effect */
};

/* without the scale of the barrel's spin */
struct weapon_barrel_definition_v2
{
	c_flags_no_init<e_weapon_barrel_definition_flags, unsigned long, k_weapon_barrel_flags_count> flags;
	real initial_rate_of_fire;
	real final_rate_of_fire;
	real rate_of_fire_acceleration_time;
	real rate_of_fire_deceleration_time;
	real blurred_rate_of_fire;
	short minimum_shots_per_fire;
	short maximum_shots_per_fire;
	real fire_recovery_time;
	real soft_recovery_fraction;
	short magazine_index;
	short rounds_per_shot;
	short minimum_rounds_loaded_per_shot;
	short rounds_between_tracers;
	string_id barrel_marker_name;
	short barrel_prediction_type;
	short firing_noise;
	real error_acceleration_time;
	real error_deceleration_time;
	real damage_error_lower_bound;
	real damage_error_upper_bound;
	real dual_error_acceleration_time;
	real dual_error_deceleration_time;
	real runtime_dual_error_acceleration_rate;
	real runtime_dual_error_deceleration_rate;
	real projectile_dual_error_inner_cone_angle;
	real projectile_dual_error_angle_lower_bound;
	real projectile_dual_error_angle_upper_bound;
	real dual_weapon_damage_scale;
	short projectile_distribution_function;
	short projectiles_per_shot;
	real projectile_distribution_angle;
	real projectile_error_inner_cone_angle;
	real projectile_error_angle_lower_bound;
	real projectile_error_angle_upper_bound;
	real_point3d first_person_weapon_offset;
	byte damage_effect_reporting_type;
	byte projectile_unused[3];
	tag_reference projectile;
	tag_reference damage_effect;
	real ejection_port_recovery_time;
	real illumination_recovery_time;
	real heat_generated_per_round;
	real age_generated_per_round;
	real overloading_time;
	real initial_angle_change_per_shot;
	real final_angle_change_per_shot;
	real angle_change_acceleration_time;
	real angle_change_deceleration_time;
	short angle_change_function;
	short unused;
	real runtime_angle_change_acceleration_rate;
	real runtime_angle_change_deceleration_rate;
	real runtime_illumination_recovery_rate;
	real runtime_ejection_port_recovery_rate;
	real runtime_rate_of_fire_acceleration_rate;
	real runtime_rate_of_fire_deceleration_rate;
	real runtime_error_acceleration_rate;
	real runtime_error_deceleration_rate;
	tag_block firing_effects;                       /* barrel_firing_effect */
};

struct _weapon_definition_v1
{
	c_flags_no_init<e_weapon_definition_flags, unsigned long, k_weapon_definition_flags_count> flags;
	c_old_string_id old_label;
	short secondary_trigger_mode;
	short maximum_alternate_shots_loaded;
	short function_modes_unused[4];
	real ready_time;
	tag_reference ready_effect;
	real heat_recovery_threshold;
	real heat_overheated_threshold;
	real heat_detonation_threshold;
	real overheated_explosion_fraction;
	real heat_loss_per_second;
	real heat_illumination;
	real overheated_heat_loss_per_second;
	real heat_unused[3];
	tag_reference overheated_effect;
	tag_reference detonation_effect;
	tag_reference melee_attack_damage;
	tag_reference melee_attack_response;
	::melee_aim_assist_parameters melee_aim_assist_parameters;
	s_melee_damage_parameters melee_damage_parameters;
	byte melee_damage_reporting_type;
	byte damage_reporting_unused[3];
	short unused0[2];
	tag_reference actor_firing_parameters;
	real near_reticle_range;
	real far_reticle_range;
	real intersection_reticle_range;
	short pad0;
	short zoom_level_count;
	real zoom_magnification_minimum;
	real zoom_magnification_maximum;
	::aim_assist_parameters aim_assist_parameters;
	short movement_penalty_mode;
	short pad;
	real forward_movement_penalty;
	real sideways_movement_penalty;
	long unused1[3];
	real scariness;
	real weapon_power_on_time;
	real weapon_power_off_time;
	tag_reference weapon_power_on_effect;
	tag_reference weapon_power_off_effect;
	real age_heat_recovery_penalty;
	real age_rate_of_fire_penalty;
	real age_misfire_start;
	real age_misfire_chance;
	real age_unused[3];
	weapon_first_person_interface_definition first_person;
	long interface_unused[5];
	tag_reference pickup_sound;
	tag_reference zoom_in_sound;
	tag_reference zoom_out_sound;
	tag_block unused_block;
	real active_camo_ding;
	real active_camo_regrowth_rate;
	string_id weapon_handle_node;
	string_id weapon_class_name;
	string_id weapon_name;
	short multiplayer_weapon_type;
	short weapon_type;
	tag_block predicted_resources;
	tag_block magazines;                            /* weapon_magazine_definition */
	long unused2[3];
};

struct weapon_definition_v1
{
	_object_definition object;
	_item_definition item;
	_weapon_definition_v1 weapon;
};

/* with effects that do damage, with triggers and barrels */
struct _weapon_definition_v2
{
	c_flags_no_init<e_weapon_definition_flags, unsigned long, k_weapon_definition_flags_count> flags;
	c_old_string_id old_label;
	short secondary_trigger_mode;
	short maximum_alternate_shots_loaded;
	short function_modes_unused[4];
	real ready_time;
	tag_reference ready_effect;
	tag_reference ready_damage_effect;
	real heat_recovery_threshold;
	real heat_overheated_threshold;
	real heat_detonation_threshold;
	real overheated_explosion_fraction;
	real heat_loss_per_second;
	real heat_illumination;
	real overheated_heat_loss_per_second;
	real heat_unused[3];
	tag_reference overheated_effect;
	tag_reference overheated_damage_effect;
	tag_reference detonation_effect;
	tag_reference detonation_damage_effect;
	tag_reference melee_attack_damage;
	tag_reference melee_attack_response;
	::melee_aim_assist_parameters melee_aim_assist_parameters;
	s_melee_damage_parameters melee_damage_parameters;
	short unused0[5];
	short zoom_level_count;
	real zoom_magnification_minimum;
	real zoom_magnification_maximum;
	::aim_assist_parameters aim_assist_parameters;
	short movement_penalty_mode;
	short pad;
	real forward_movement_penalty;
	real sideways_movement_penalty;
	long unused1[3];
	real scariness;
	real weapon_power_on_time;
	real weapon_power_off_time;
	tag_reference weapon_power_on_effect;
	tag_reference weapon_power_off_effect;
	long unused2[8];
	real age_heat_recovery_penalty;
	real age_rate_of_fire_penalty;
	real age_misfire_start;
	real age_misfire_chance;
	real age_unused[3];
	weapon_first_person_interface_definition first_person;
	long interface_unused[5];
	tag_reference pickup_sound;
	tag_reference zoom_in_sound;
	tag_reference zoom_out_sound;
	long unused3[3];
	real active_camo_ding;
	real active_camo_regrowth_rate;
	string_id weapon_handle_node;
	string_id weapon_class_name;
	string_id weapon_name;
	short multiplayer_weapon_type;
	short weapon_type;
	short weapon_tracking_type;
	short pad2;
	tag_block predicted_resources;
	tag_block magazines;                            /* weapon_magazine_definition */
	long unused4[3];
	tag_block triggers;                             /* weapon_trigger_definition */
	tag_block barrels;                              /* weapon_barrel_definition */
	real runtime_weapon_power_on_velocity;
	real runtime_weapon_power_off_velocity;
};

struct weapon_definition_v2
{
	_object_definition object;
	_item_definition item;
	_weapon_definition_v2 weapon;
};

/* with an interface for every type of player character */
struct _weapon_definition_v3
{
	c_flags_no_init<e_weapon_definition_flags, unsigned long, k_weapon_definition_flags_count> flags;
	c_old_string_id old_label;
	short secondary_trigger_mode;
	short maximum_alternate_shots_loaded;
	real turn_on_time;
	long unused;
	real ready_time;
	tag_reference ready_effect;
	tag_reference ready_damage_effect;
	real heat_recovery_threshold;
	real heat_overheated_threshold;
	real heat_detonation_threshold;
	real overheated_explosion_fraction;
	real heat_loss_per_second;
	real heat_illumination;
	real overheated_heat_loss_per_second;
	real heat_unused[3];
	tag_reference overheated_effect;
	tag_reference overheated_damage_effect;
	tag_reference detonation_effect;
	tag_reference detonation_damage_effect;
	tag_reference melee_attack_damage;
	tag_reference melee_attack_response;
	::melee_aim_assist_parameters melee_aim_assist_parameters;
	s_melee_damage_parameters melee_damage_parameters;
	byte melee_damage_reporting_type;
	byte damage_reporting_unused[3];
	short unused0[3];
	short zoom_level_count;
	real zoom_magnification_minimum;
	real zoom_magnification_maximum;
	::aim_assist_parameters aim_assist_parameters;
	short movement_penalty_mode;
	short pad;
	real forward_movement_penalty;
	real sideways_movement_penalty;
	long unused1[3];
	real scariness;
	real weapon_power_on_time;
	real weapon_power_off_time;
	tag_reference weapon_power_on_effect;
	tag_reference weapon_power_off_effect;
	long unused2[8];
	real age_heat_recovery_penalty;
	real age_rate_of_fire_penalty;
	real age_misfire_start;
	real age_misfire_chance;
	real age_unused[3];
	tag_reference pickup_sound;
	tag_reference zoom_in_sound;
	tag_reference zoom_out_sound;
	real active_camo_ding;
	real active_camo_regrowth_rate;
	string_id weapon_handle_node;
	string_id weapon_class_name;
	string_id weapon_name;
	short multiplayer_weapon_type;
	short weapon_type;
	short weapon_tracking_type;
	short pad2;
	weapon_interface_definition_new interface_definition;
	tag_block predicted_resources;
	tag_block magazines;                            /* weapon_magazine_definition */
	long unused3[3];
	tag_block triggers;                             /* weapon_trigger_definition */
	tag_block barrels;                              /* weapon_barrel_definition */
	real runtime_weapon_power_on_velocity;
	real runtime_weapon_power_off_velocity;
	long unused4[4];
	real first_person_movement_max_acceleration;
	real first_person_movement_max_velocity;
	real first_person_turning_max_acceleration;
	real first_person_turning_max_velocity;
	long unused5[4];
	tag_reference deployed_vehicle;
};

struct weapon_definition_v3
{
	_object_definition object;
	_item_definition item;
	_weapon_definition_v3 weapon;
};

/* ---------- prototypes */

real weapon_definition_get_damage_potential(long weapon_definition_index, real *rounds_per_second);
static bool convert_weapon_ammunition_object_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_weapon_magazine_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_barrel_firing_effect_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_weapon_barrel_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_weapon_barrel_definition_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_weapon_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_weapon_definition_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_weapon_definition_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static char *weapon_trigger_format(long tag_index, tag_block *block, long trigger_index, char *string, long string_size);
static char *weapon_barrel_format(long tag_index, tag_block *block, long barrel_index, char *string, long string_size);
static char *weapon_magazine_format(long tag_index, tag_block *block, long magazine_index, char *string, long string_size);
static bool melee_damage_parameters_postprocess(long tag_index, void *element, bool for_editing);
static bool weapon_postprocess(long tag_index, bool for_editing);
static bool weapon_block_postprocess(long tag_index, void *element, bool for_editing);

/* ---------- globals */

/* defined by others */
extern enum_definition ai_sound_volume_enum;
extern enum_definition damage_reporting_type_enum;
extern enum_definition global_transition_functions_enum;
extern tag_block_definition predicted_resource_block;
extern tag_reference_definition global_animation_graph_reference;
extern tag_reference_definition global_damage_reference;
extern tag_reference_definition global_effect_reference;
extern tag_reference_definition global_sound_reference;
extern bool g_cache_file_build_in_progress;
extern bool global_scenario_load_masterchief;
extern bool global_scenario_load_dervish;
extern bool global_scenario_load_multiplayer_characters;
extern tag_block_definition g_null_block;
char *format_player_representation(long tag_index, tag_block *block, long block_index, char *string, unsigned int string_size);

extern tag_reference_definition global_equipment_reference;

static tag_reference_definition weapon_actor_firing_parameters_reference = { 2, CHARACTER_DEFINITION_TAG };

static unsigned long weapon_effect_reference_group_tags[] = { SOUND_DEFINITION_TAG, EFFECT_DEFINITION_TAG, NONE };
static tag_reference_definition weapon_effect_reference = { 0, NONE, weapon_effect_reference_group_tags };

static TAG_REFERENCE_DEFINITION(weapon_deployed_vehicle_reference, VEHICLE_DEFINITION_TAG);

static tag_field weapon_ammunition_object_fields_v1[] =
{
	{ _field_short_integer, "rounds" },
	FIELD_PAD(10),
	{ _field_tag_reference, "equipment^", &global_equipment_reference },
	FIELD_TERMINATOR
};

static tag_field weapon_ammunition_object_fields_v2[] =
{
	{ _field_short_integer, "rounds" },
	FIELD_PAD(2),
	{ _field_tag_reference, "equipment^", &global_equipment_reference },
	FIELD_TERMINATOR
};

static tag_field_set magazine_objects_field_sets[] =
{
	TAG_FIELD_SET(weapon_ammunition_object_fields_v1, 0, convert_weapon_ammunition_object_v1, sizeof(weapon_ammunition_object_v1)),
	TAG_FIELD_SET(weapon_ammunition_object_fields_v2, 0, NULL, sizeof(weapon_ammunition_object))
};

static TAG_BLOCK_WITH_FIELD_SETS(magazine_objects, "magazine_objects", MAXIMUM_NUMBER_OF_MAGAZINE_OBJECTS_PER_MAGAZINE, magazine_objects_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(weapon_magazine_flags, NUMBER_OF_WEAPON_MAGAZINE_FLAGS)
{
	"wastes rounds when reloaded",
	"every round must be chambered"
};

static tag_field weapon_magazine_fields_v1[] =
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

static tag_field weapon_magazine_fields_v2[] =
{
	{ _field_long_flags, "flags", &weapon_magazine_flags },
	{ _field_short_integer, "rounds recharged:per second" },
	{ _field_short_integer, "rounds total initial" },
	{ _field_short_integer, "rounds total maximum" },
	{ _field_short_integer, "rounds loaded maximum" },
	FIELD_PAD(4),
	FIELD_USELESS_PAD(4),
	{ _field_real, "reload time:seconds#the length of time it takes to load a single magazine into the weapon" },
	{ _field_short_integer, "rounds reloaded" },
	FIELD_PAD(2),
	{ _field_real, "chamber time:seconds#the length of time it takes to chamber the next round" },
	FIELD_PAD(8),
	FIELD_PAD(16),
	{ _field_tag_reference, "reloading effect", &weapon_effect_reference },
	{ _field_tag_reference, "reloading damage effect", &global_damage_reference },
	{ _field_tag_reference, "chambering effect", &weapon_effect_reference },
	{ _field_tag_reference, "chambering damage effect", &global_damage_reference },
	FIELD_USELESS_PAD(12),
	{ _field_block, "magazines", &magazine_objects },
	FIELD_TERMINATOR
};

static tag_field_set magazines_field_sets[] =
{
	TAG_FIELD_SET(weapon_magazine_fields_v1, 0, convert_weapon_magazine_definition_v1, sizeof(weapon_magazine_definition_v1)),
	TAG_FIELD_SET(weapon_magazine_fields_v2, 0, NULL, sizeof(weapon_magazine_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(magazines, "magazines", MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON, magazines_field_sets, NULL, weapon_magazine_format, NULL, NULL);

TAG_ENUM(weapon_barrel_prediction_type_enum, k_barrel_prediction_type_count)
{
	"none",
	"continuous",
	"instant"
};

static tag_field barrel_firing_effect_fields_v1[] =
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

static tag_field barrel_firing_effect_fields_v2[] =
{
	{ _field_short_integer, "shot count lower bound#the minimum number of times this firing effect will be used, once it has been chosen" },
	{ _field_short_integer, "shot count upper bound#the maximum number of times this firing effect will be used, once it has been chosen" },
	{ _field_tag_reference, "firing effect^#this effect is used when the weapon is loaded and fired normally", &weapon_effect_reference },
	{ _field_tag_reference, "misfire effect#this effect is used when the weapon is loaded but fired while overheated", &weapon_effect_reference },
	{ _field_tag_reference, "empty effect#this effect is used when the weapon is not loaded", &weapon_effect_reference },
	{ _field_tag_reference, "firing damage#this effect is used when the weapon is loaded and fired normally", &global_damage_reference },
	{ _field_tag_reference, "misfire damage#this effect is used when the weapon is loaded but fired while overheated", &global_damage_reference },
	{ _field_tag_reference, "empty damage#this effect is used when the weapon is not loaded", &global_damage_reference },
	FIELD_TERMINATOR
};

static tag_field_set barrel_firing_effect_block_field_sets[] =
{
	TAG_FIELD_SET(barrel_firing_effect_fields_v1, 0, convert_barrel_firing_effect_v1, sizeof(barrel_firing_effect_v1)),
	TAG_FIELD_SET(barrel_firing_effect_fields_v2, 0, NULL, sizeof(barrel_firing_effect))
};

static TAG_BLOCK_WITH_FIELD_SETS(barrel_firing_effect_block, "barrel_firing_effect_block", k_weapon_barrel_effect_count, barrel_firing_effect_block_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(weapon_barrel_flags, k_weapon_barrel_flags_count)
{
	"tracks fired projectile#poo poo ca ca pee pee",
	"random firing effects#rather than being chosen sequentially, firing effects are picked randomly",
	"can fire with partial ammo#allows a weapon to be fired as long as there is a non-zero amount of ammunition loaded",
	"projectiles use weapon origin#instead of coming out of the magic first person camera origin, the projectiles for this weapon actually come out of the gun",
	"ejects during chamber#this trigger's ejection port is started during the key frame of its chamber animation",
	"use error when unzoomed",
	"projectile vector cannot be adjusted#projectiles fired by this weapon cannot have their direction adjusted by the AI to hit the target",
	"projectiles have identical error",
	"projectiles fire parallel#If there are multiple guns for this trigger, the projectiles emerge in parallel beams (rather than independant aiming)",
	"cant fire when others firing",
	"cant fire when others recovering",
	"don't clear fire bit after recovering",
	"stagger fire across multiple markers",
	"fires locked projectiles"
};

TAG_ENUM(weapon_barrel_distribution_function_enum, k_weapon_barrel_distribution_count)
{
	"point",
	"horizontal fan"
};

static tag_field weapon_barrel_damage_effect_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field weapon_barrel_damage_effect_fields_v2[] =
{
	{ _field_tag_reference, "damage effect", &global_damage_reference },
	FIELD_TERMINATOR
};

static tag_field_set weapon_barrel_damage_effect_struct_block_field_sets[] =
{
	TAG_FIELD_SET(weapon_barrel_damage_effect_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(weapon_barrel_damage_effect_fields_v2, 0, NULL, sizeof(struct tag_reference))
};

static TAG_BLOCK_WITH_FIELD_SETS(weapon_barrel_damage_effect_struct_block, "weapon_barrel_damage_effect_struct", 1, weapon_barrel_damage_effect_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition weapon_barrel_damage_effect_struct = { "weapon_barrel_damage_effect_struct", 'wbde', "", &weapon_barrel_damage_effect_struct_block };

static tag_field weapon_barrel_definition_fields_v1[] =
{
	{ _field_long_flags, "flags", &weapon_barrel_flags },
	{ _field_real_bounds, "rounds per second#the number of firing effects created per second" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final rounds per second" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return from its final rounds per second to its initial" },
	{ _field_real_fraction, "blurred rate of fire#a percentage between 0 and 1 which controls how soon in its firing animation the weapon blurs" },
	{ _field_short_integer_bounds, "shots per fire#allows designer caps to the shots you can fire from one firing action" },
	{ _field_real, "fire recovery time:seconds#how long after a set of shots it takes before the barrel can fire again" },
	{ _field_real_fraction, "soft recovery fraction#how much of the recovery allows shots to be queued" },
	{ _field_short_block_index, "magazine#the magazine from which this trigger draws its ammunition", &magazines },
	{ _field_short_integer, "rounds per shot#the number of rounds expended to create a single firing effect" },
	{ _field_short_integer, "minimum rounds loaded#the minimum number of rounds necessary to fire the weapon" },
	{ _field_short_integer, "rounds between tracers#the number of non-tracer rounds fired between tracers" },
	{ _field_string_id, "optional barrel marker name" },
	FIELD_PAD(2),
	{ _field_enum, "firing noise#how loud this weapon appears to the AI", &ai_sound_volume_enum },
	FIELD_PAD(8),
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final error" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial error" },
	{ _field_real_bounds, "damage error#the range of angles (in degrees) that a damaged weapon will skew fire" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final error" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial error" },
	FIELD_PAD(8),
	{ _field_angle, "minimum error:degrees" },
	{ _field_angle_bounds, "error angle:degrees" },
	{ _field_real_fraction, "dual wield damage scale" },
	FIELD_PAD(20),
	{ _field_enum, "distribution function", &weapon_barrel_distribution_function_enum },
	{ _field_short_integer, "projectiles per shot" },
	{ _field_real, "distribution angle:degrees" },
	FIELD_PAD(4),
	{ _field_angle, "minimum error:degrees" },
	{ _field_angle_bounds, "error angle:degrees" },
	{ _field_real_point3d, "first person offset:world units#+x is forward, +z is up, +y is left" },
	{ _field_char_enum, "damage effect reporting type", &damage_reporting_type_enum },
	FIELD_PAD(3),
	{ _field_tag_reference, "projectile", &global_projectile_reference },
	{ _field_struct, "eh", &weapon_barrel_damage_effect_struct },
	{ _field_real, "ejection port recovery time#the amount of time (in seconds) it takes for the ejection port to transition from 1.0 (open) to 0.0 (closed) after a shot has been fired" },
	{ _field_real, "illumination recovery time#the amount of time (in seconds) it takes the illumination function to transition from 1.0 (bright) to 0.0 (dark) after a shot has been fired" },
	FIELD_PAD(12),
	{ _field_real_fraction, "heat generated per round:[0,1]#the amount of heat generated each time the trigger is fired" },
	{ _field_real_fraction, "age generated per round:[0,1]#the amount the weapon ages each time the trigger is fired" },
	FIELD_PAD(4),
	{ _field_real, "overload time:seconds#the next trigger fires this often while holding down this trigger" },
	FIELD_PAD(8),
	{ _field_angle_bounds, "angle change per shot#angle change per shot of the weapon during firing" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final angle change per shot" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial angle change per shot" },
	{ _field_enum, "angle change function#function used to scale between initial and final angle change per shot", &global_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_PAD(8),
	{ _field_enum, "prediction type", &weapon_barrel_prediction_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(24),
	{ _field_block, "firing effects#firing effects determine what happens when this trigger is fired", &barrel_firing_effect_block },
	FIELD_TERMINATOR
};

static tag_field weapon_barrel_definition_fields_v2[] =
{
	{ _field_long_flags, "flags", &weapon_barrel_flags },
	FIELD_EXPLANATION("firing", ""),
	{ _field_real_bounds, "rounds per second#the number of firing effects created per second" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final rounds per second" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return from its final rounds per second to its initial" },
	{ _field_real_fraction, "blurred rate of fire#a percentage between 0 and 1 which controls how soon in its firing animation the weapon blurs" },
	{ _field_short_integer_bounds, "shots per fire#allows designer caps to the shots you can fire from one firing action" },
	{ _field_real, "fire recovery time:seconds#how long after a set of shots it takes before the barrel can fire again" },
	{ _field_real_fraction, "soft recovery fraction#how much of the recovery allows shots to be queued" },
	{ _field_short_block_index, "magazine#the magazine from which this trigger draws its ammunition", &magazines },
	{ _field_short_integer, "rounds per shot#the number of rounds expended to create a single firing effect" },
	{ _field_short_integer, "minimum rounds loaded#the minimum number of rounds necessary to fire the weapon" },
	{ _field_short_integer, "rounds between tracers#the number of non-tracer rounds fired between tracers" },
	{ _field_string_id, "optional barrel marker name" },
	FIELD_EXPLANATION("prediction properties", "what the behavior of this barrel is in a predicted network game"),
	{ _field_enum, "prediction type", &weapon_barrel_prediction_type_enum },
	{ _field_enum, "firing noise#how loud this weapon appears to the AI", &ai_sound_volume_enum },
	FIELD_EXPLANATION("error", ""),
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final error" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial error" },
	{ _field_real_bounds, "damage error#the range of angles (in degrees) that a damaged weapon will skew fire" },
	FIELD_EXPLANATION("dual weapon error", ""),
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final error" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial error" },
	FIELD_PAD(8),
	{ _field_angle, "minimum error:degrees" },
	{ _field_angle_bounds, "error angle:degrees" },
	{ _field_real_fraction, "dual wield damage scale" },
	FIELD_EXPLANATION("projectile", ""),
	{ _field_enum, "distribution function", &weapon_barrel_distribution_function_enum },
	{ _field_short_integer, "projectiles per shot" },
	{ _field_real, "distribution angle:degrees" },
	{ _field_angle, "minimum error:degrees" },
	{ _field_angle_bounds, "error angle:degrees" },
	{ _field_real_point3d, "first person offset:world units#+x is forward, +z is up, +y is left" },
	{ _field_char_enum, "damage effect reporting type", &damage_reporting_type_enum },
	FIELD_PAD(3),
	{ _field_tag_reference, "projectile", &global_projectile_reference },
	{ _field_struct, "eh", &weapon_barrel_damage_effect_struct },
	FIELD_EXPLANATION("misc", ""),
	{ _field_real, "ejection port recovery time#the amount of time (in seconds) it takes for the ejection port to transition from 1.0 (open) to 0.0 (closed) after a shot has been fired" },
	{ _field_real, "illumination recovery time#the amount of time (in seconds) it takes the illumination function to transition from 1.0 (bright) to 0.0 (dark) after a shot has been fired" },
	{ _field_real_fraction, "heat generated per round:[0,1]#the amount of heat generated each time the trigger is fired" },
	{ _field_real_fraction, "age generated per round:[0,1]#the amount the weapon ages each time the trigger is fired" },
	{ _field_real, "overload time:seconds#the next trigger fires this often while holding down this trigger" },
	FIELD_EXPLANATION("angle change (recoil)", ""),
	{ _field_angle_bounds, "angle change per shot#angle change per shot of the weapon during firing" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final angle change per shot" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial angle change per shot" },
	{ _field_enum, "angle change function#function used to scale between initial and final angle change per shot", &global_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_PAD(8),
	FIELD_PAD(24),
	{ _field_block, "firing effects#firing effects determine what happens when this trigger is fired", &barrel_firing_effect_block },
	FIELD_TERMINATOR
};

static tag_field weapon_barrel_definition_fields[] =
{
	{ _field_long_flags, "flags", &weapon_barrel_flags },
	FIELD_EXPLANATION("firing", ""),
	{ _field_real_bounds, "rounds per second#the number of firing effects created per second" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final rounds per second" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return from its final rounds per second to its initial" },
	{ _field_real_fraction, "barrel spin scale#scale the barrel spin speed by this amount" },
	{ _field_real_fraction, "blurred rate of fire#a percentage between 0 and 1 which controls how soon in its firing animation the weapon blurs" },
	{ _field_short_integer_bounds, "shots per fire#allows designer caps to the shots you can fire from one firing action" },
	{ _field_real, "fire recovery time:seconds#how long after a set of shots it takes before the barrel can fire again" },
	{ _field_real_fraction, "soft recovery fraction#how much of the recovery allows shots to be queued" },
	{ _field_short_block_index, "magazine#the magazine from which this trigger draws its ammunition", &magazines },
	{ _field_short_integer, "rounds per shot#the number of rounds expended to create a single firing effect" },
	{ _field_short_integer, "minimum rounds loaded#the minimum number of rounds necessary to fire the weapon" },
	{ _field_short_integer, "rounds between tracers#the number of non-tracer rounds fired between tracers" },
	{ _field_string_id, "optional barrel marker name" },
	FIELD_EXPLANATION("prediction properties", "what the behavior of this barrel is in a predicted network game"),
	{ _field_enum, "prediction type", &weapon_barrel_prediction_type_enum },
	{ _field_enum, "firing noise#how loud this weapon appears to the AI", &ai_sound_volume_enum },
	FIELD_EXPLANATION("error", ""),
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final error" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial error" },
	{ _field_real_bounds, "damage error#the range of angles (in degrees) that a damaged weapon will skew fire" },
	FIELD_EXPLANATION("dual weapon error", ""),
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final error" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial error" },
	FIELD_PAD(8),
	{ _field_angle, "minimum error:degrees" },
	{ _field_angle_bounds, "error angle:degrees" },
	{ _field_real_fraction, "dual wield damage scale" },
	FIELD_EXPLANATION("projectile", ""),
	{ _field_enum, "distribution function", &weapon_barrel_distribution_function_enum },
	{ _field_short_integer, "projectiles per shot" },
	{ _field_real, "distribution angle:degrees" },
	{ _field_angle, "minimum error:degrees" },
	{ _field_angle_bounds, "error angle:degrees" },
	{ _field_real_point3d, "first person offset:world units#+x is forward, +z is up, +y is left" },
	{ _field_char_enum, "damage effect reporting type", &damage_reporting_type_enum },
	FIELD_PAD(3),
	{ _field_tag_reference, "projectile", &global_projectile_reference },
	{ _field_struct, "eh", &weapon_barrel_damage_effect_struct },
	FIELD_EXPLANATION("misc", ""),
	{ _field_real, "ejection port recovery time#the amount of time (in seconds) it takes for the ejection port to transition from 1.0 (open) to 0.0 (closed) after a shot has been fired" },
	{ _field_real, "illumination recovery time#the amount of time (in seconds) it takes the illumination function to transition from 1.0 (bright) to 0.0 (dark) after a shot has been fired" },
	{ _field_real_fraction, "heat generated per round:[0,1]#the amount of heat generated each time the trigger is fired" },
	{ _field_real_fraction, "age generated per round:[0,1]#the amount the weapon ages each time the trigger is fired" },
	{ _field_real, "overload time:seconds#the next trigger fires this often while holding down this trigger" },
	FIELD_EXPLANATION("angle change (recoil)", ""),
	{ _field_angle_bounds, "angle change per shot#angle change per shot of the weapon during firing" },
	{ _field_real, "acceleration time:seconds#the continuous firing time it takes for the weapon to achieve its final angle change per shot" },
	{ _field_real, "deceleration time:seconds#the continuous idle time it takes for the weapon to return to its initial angle change per shot" },
	{ _field_enum, "angle change function#function used to scale between initial and final angle change per shot", &global_transition_functions_enum },
	FIELD_PAD(2),
	FIELD_PAD(8),
	FIELD_PAD(24),
	{ _field_block, "firing effects#firing effects determine what happens when this trigger is fired", &barrel_firing_effect_block },
	FIELD_TERMINATOR
};

static tag_field_set weapon_barrels_field_sets[] =
{
	TAG_FIELD_SET(weapon_barrel_definition_fields_v1, 0, convert_weapon_barrel_definition_v1, sizeof(weapon_barrel_definition_v1)),
	TAG_FIELD_SET(weapon_barrel_definition_fields_v2, 0, convert_weapon_barrel_definition_v2, sizeof(weapon_barrel_definition_v2)),
	TAG_FIELD_SET(weapon_barrel_definition_fields, 0, NULL, sizeof(weapon_barrel_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(weapon_barrels, "weapon_barrels", k_weapon_barrel_count, weapon_barrels_field_sets, NULL, weapon_barrel_format, NULL, NULL);

TAG_ENUM(weapon_trigger_input_enum, k_weapon_trigger_input_count)
{
	"right trigger",
	"left trigger",
	"melee attack"
};

TAG_ENUM(weapon_trigger_overcharged_action_enum, k_weapon_trigger_overcharged_action_count)
{
	"none",
	"explode",
	"discharge"
};

TAG_ENUM(weapon_trigger_behavior_enum, k_weapon_trigger_behavior_count)
{
	"spew",
	"latch",
	"latch-autofire",
	"charge",
	"latch-zoom",
	"latch-rocketlauncher"
};

TAG_ENUM(weapon_trigger_autofire_action_enum, k_weapon_trigger_autofire_action_count)
{
	"fire",
	"charge",
	"track",
	"fire other"
};

TAG_ENUM(weapon_trigger_prediction_type_enum, k_trigger_prediction_type_count)
{
	"none",
	"spew",
	"charge"
};

TAG_FLAGS(weapon_trigger_flags, k_weapon_trigger_flags_count)
{
	"autofire single action only"
};

TAG_STRUCT(weapon_trigger_autofire_struct, 'wtas', "", sizeof(struct weapon_trigger_definition::s_autofire_fields))
{
	FIELD_EXPLANATION("AUTOFIRE", ""),
	{ _field_real, "autofire time" },
	{ _field_real, "autofire throw" },
	{ _field_enum, "secondary action", &weapon_trigger_autofire_action_enum },
	{ _field_enum, "primary action", &weapon_trigger_autofire_action_enum },
	FIELD_TERMINATOR
};

TAG_STRUCT(weapon_trigger_charging_struct, 'wtcs', "", sizeof(struct weapon_trigger_definition::s_charging_fields))
{
	FIELD_EXPLANATION("CHARGING", ""),
	{ _field_real, "charging time:seconds#the amount of time it takes for this trigger to become fully charged" },
	{ _field_real, "charged time:seconds#the amount of time this trigger can be charged before becoming overcharged" },
	{ _field_enum, "overcharged action", &weapon_trigger_overcharged_action_enum },
	FIELD_PAD(2),
	{ _field_real, "charged illumination:[0,1]#the amount of illumination given off when the weapon is fully charged" },
	{ _field_real, "spew time:seconds#length of time the weapon will spew (fire continuously) while discharging" },
	{ _field_tag_reference, "charging effect#the charging effect is created once when the trigger begins to charge", &weapon_effect_reference },
	{ _field_tag_reference, "charging damage effect#the charging effect is created once when the trigger begins to charge", &global_damage_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_triggers, k_weapon_trigger_count, sizeof(struct weapon_trigger_definition), NULL, weapon_trigger_format, NULL)
{
	{ _field_long_flags, "flags", &weapon_trigger_flags },
	{ _field_enum, "input", &weapon_trigger_input_enum },
	{ _field_enum, "behavior", &weapon_trigger_behavior_enum },
	{ _field_short_block_index, "primary barrel", &weapon_barrels },
	{ _field_short_block_index, "secondary barrel", &weapon_barrels },
	{ _field_enum, "prediction", &weapon_trigger_prediction_type_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(28),
	{ _field_struct, "autofire", &weapon_trigger_autofire_struct },
	{ _field_struct, "charging", &weapon_trigger_charging_struct },
	FIELD_TERMINATOR
};

TAG_FLAGS(weapon_flags, k_weapon_definition_flags_count)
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
	"AIs use weapon melee damage",
	"forces no binoculars",
	"loop fp firing animation",
	"prevents sprinting",
	"cannot fire while boosting",
	"prevents driving",
	"prevents gunning",
	"can be dual wielded",
	"can only be dual wielded",
	"melee only",
	"cant fire if parent dead",
	"weapon ages with each kill",
	"weapon uses old dual fire error code",
	"primary trigger melee attacks",
	"cannot be used by player"
};

GLOBAL_TAG_ENUM(weapon_export_functions, 24)
{
	"ready",
	"power",
	"turned_on",
	"heat",
	"overheated",
	"illumination",
	"primary_ammunition",
	"primary_ammunition_ones",
	"primary_ammunition_tens",
	"secondary_ammunition",
	"primary_ejection_port",
	"secondary_ejection_port",
	"primary_rate_of_fire",
	"secondary_rate_of_fire",
	"primary_firing",
	"secondary_firing",
	"primary_charged",
	"secondary_charged",
	"integrated_light",
	"age",
	"primary_trigger_down",
	"secondary_trigger_down",
	"barrel_spin",
	"warthog_chaingun_illumination"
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

TAG_ENUM(weapon_type_enum, 6)
{
	"undefined",
	"shotgun",
	"needler",
	"plasma pistol",
	"plasma rifle",
	"rocket launcher"
};

TAG_ENUM(weapon_tracking_type_enum, NUMBER_OF_WEAPON_TRACKING_TYPES)
{
	"no tracking",
	"human tracking",
	"plasma tracking"
};

TAG_ENUM(weapon_multiplayer_type_enum, NUMBER_OF_MULTIPLAYER_WEAPON_TYPES)
{
	"none",
	"ctf flag",
	"oddball ball",
	"headhunter head",
	"juggernaut powerup"
};

static TAG_REFERENCE_DEFINITION(weapon_first_person_model_reference, RENDER_MODEL_DEFINITION_TAG);

TAG_STRUCT(aim_assist_struct, 'easd', "", sizeof(struct aim_assist_parameters))
{
	{ _field_angle, "autoaim angle:degrees#the maximum angle that autoaim works at full strength" },
	{ _field_real, "autoaim range:world units#the maximum distance that autoaim works at full strength" },
	{ _field_angle, "magnetism angle:degrees#the maximum angle that magnetism works at full strength" },
	{ _field_real, "magnetism range:world units#the maximum distance that magnetism works at full strength" },
	{ _field_angle, "deviation angle:degrees#the maximum angle that a projectile is allowed to deviate from the gun barrel" },
	FIELD_PAD(4),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static tag_field melee_aim_assist_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field melee_aim_assist_fields_v2[] =
{
	{ _field_angle, "magnetism angle:degrees#the maximum angle that magnetism works at full strength" },
	{ _field_real, "magnetism range:world units#the maximum distance that magnetism works at full strength" },
	FIELD_USELESS_PAD(8),
	{ _field_real, "throttle magnitude" },
	{ _field_real, "throttle minimum distance" },
	{ _field_angle, "throttle maximum adjustment angle:degrees" },
	FIELD_USELESS_PAD(4),
	FIELD_TERMINATOR
};

static tag_field_set melee_aim_assist_struct_block_field_sets[] =
{
	TAG_FIELD_SET(melee_aim_assist_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(melee_aim_assist_fields_v2, 0, NULL, sizeof(melee_aim_assist_parameters))
};

static TAG_BLOCK_WITH_FIELD_SETS(melee_aim_assist_struct_block, "melee_aim_assist_struct", 1, melee_aim_assist_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition melee_aim_assist_struct = { "melee_aim_assist_struct", 'masd', "", &melee_aim_assist_struct_block };

static tag_field melee_damage_parameters_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field melee_damage_parameters_fields_v2[] =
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
	{ _field_tag_reference, "lunge melee damage#this is only important for the energy sword", &global_damage_reference },
	{ _field_tag_reference, "lunge melee response#this is only important for the energy sword", &global_damage_reference },
	FIELD_TERMINATOR
};

static tag_field_set melee_damage_parameters_struct_block_field_sets[] =
{
	TAG_FIELD_SET(melee_damage_parameters_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(melee_damage_parameters_fields_v2, 0, NULL, sizeof(s_melee_damage_parameters))
};

static TAG_BLOCK_WITH_FIELD_SETS(melee_damage_parameters_struct_block, "melee_damage_parameters_struct", 1, melee_damage_parameters_struct_block_field_sets, melee_damage_parameters_postprocess, NULL, NULL, NULL);

static tag_struct_definition melee_damage_parameters_struct = { "melee_damage_parameters_struct", 'mdps', "", &melee_damage_parameters_struct_block };

static tag_field weapon_tracking_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field weapon_tracking_fields_v2[] =
{
	{ _field_enum, "tracking type", &weapon_tracking_type_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set weapon_tracking_struct_block_field_sets[] =
{
	TAG_FIELD_SET(weapon_tracking_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(weapon_tracking_fields_v2, 0, NULL, sizeof(word)*2)
};

static TAG_BLOCK_WITH_FIELD_SETS(weapon_tracking_struct_block, "weapon_tracking_struct", 1, weapon_tracking_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition weapon_tracking_struct = { "weapon_tracking_struct", 'wtsf', "", &weapon_tracking_struct_block };

static tag_reference_definition weapon_first_person_interface_model_reference = { 2, RENDER_MODEL_DEFINITION_TAG };

static tag_reference_definition weapon_first_person_interface_animations_reference = { 2, MODEL_ANIMATION_GRAPH_TAG };

TAG_BLOCK(weapon_first_person_interface_block, k_player_character_type_count, sizeof(struct weapon_first_person_interface_definition), NULL, format_player_representation, NULL)
{
	{ _field_tag_reference, "first person model", &weapon_first_person_interface_model_reference },
	{ _field_tag_reference, "first person animations", &weapon_first_person_interface_animations_reference },
	FIELD_TERMINATOR
};

TAG_STRUCT(weapon_shared_interface_struct, 'wSiS', "", sizeof(struct tag_reference))
{
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

TAG_STRUCT(weapon_interface_struct, 'wItS', "", sizeof(struct weapon_interface_definition_new))
{
	FIELD_EXPLANATION("interface", ""),
	{ _field_struct, "shared interface", &weapon_shared_interface_struct },
	{ _field_block, "first person", &weapon_first_person_interface_block },
	{ _field_tag_reference, "new hud interface", &global_new_hud_definition_reference },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_weapon_reference, WEAPON_DEFINITION_TAG);

static tag_field weapon_fields_v1[] =
{
	{ _field_long_flags, "flags", &weapon_flags },
	{ _field_old_string_id, "" },
	{ _field_enum, "secondary trigger mode", &weapon_secondary_trigger_mode_enum },
	{ _field_short_integer, "maximum alternate shots loaded#if the second trigger loads alternate ammunition, this is the maximum number of shots that can be loaded at a time" },
	FIELD_PAD(8),
	{ _field_real, "ready time:seconds" },
	{ _field_tag_reference, "ready effect", &weapon_effect_reference },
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
	{ _field_struct, "melee aim assist", &melee_aim_assist_struct },
	{ _field_struct, "melee damage parameters", &melee_damage_parameters_struct },
	{ _field_char_enum, "melee damage reporting type", &damage_reporting_type_enum },
	FIELD_PAD(3),
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_tag_reference, "actor firing parameters", &weapon_actor_firing_parameters_reference },
	{ _field_real, "near reticle range:world units#the range at which the closer of the two static target reticles will be drawn" },
	{ _field_real, "far reticle range:world units#the range at which the farther of the two static target reticles will be drawn" },
	{ _field_real, "intersection reticle range#the maximum range at which the dynamic target reticle will be drawn" },
	FIELD_PAD(2),
	{ _field_short_integer, "magnification levels#the number of magnification levels this weapon allows" },
	{ _field_real_bounds, "magnification range" },
	{ _field_struct, "weapon aim assist", &aim_assist_struct },
	{ _field_enum, "movement penalized", &weapon_movement_penalty_mode_enum },
	FIELD_PAD(2),
	{ _field_real_fraction, "forward movement penalty#percent slowdown to forward movement for units carrying this weapon" },
	{ _field_real_fraction, "sideways movement penalty#percent slowdown to sideways and backward movement for units carrying this weapon" },
	FIELD_PAD(4),
	FIELD_PAD(8),
	{ _field_real, "AI scariness" },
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
	{ _field_tag_reference, "first person animations", &global_animation_graph_reference },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_tag_reference, "pickup sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-in sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-out sound", &global_sound_reference },
	{ _field_block, "", &g_null_block },
	{ _field_real, "active camo ding#how much to decrease active camo when a round is fired" },
	{ _field_real, "active camo regrowth rate#how fast to increase active camo (per tick) when a round is fired" },
	{ _field_string_id, "handle node#the node that get's attached to the unit's hand" },
	{ _field_string_id, "weapon class" },
	{ _field_string_id, "weapon name" },
	{ _field_enum, "multiplayer weapon type", &weapon_multiplayer_type_enum },
	{ _field_enum, "weapon type", &weapon_type_enum },
	{ _field_block, "predicted resources", &predicted_resource_block },
	{ _field_block, "magazines", &magazines },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static tag_field weapon_fields_v2[] =
{
	FIELD_EXPLANATION("$$$ WEAPON $$$", "All weapons should have 'primary trigger' and 'secondary trigger' markers as appropriate.\nBlurred permutations are called '$primary-blur' and '$secondary-blur'."),
	{ _field_long_flags, "flags", &weapon_flags },
	{ _field_old_string_id, "" },
	{ _field_enum, "secondary trigger mode", &weapon_secondary_trigger_mode_enum },
	{ _field_short_integer, "maximum alternate shots loaded#if the second trigger loads alternate ammunition, this is the maximum number of shots that can be loaded at a time" },
	FIELD_EXPLANATION("old obsolete export to functions", ""),
	FIELD_PAD(8),
	{ _field_real, "ready time:seconds" },
	{ _field_tag_reference, "ready effect", &weapon_effect_reference },
	{ _field_tag_reference, "ready damage effect", &global_damage_reference },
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
	{ _field_tag_reference, "overheated damage effect", &global_damage_reference },
	{ _field_tag_reference, "detonation", &weapon_effect_reference },
	{ _field_tag_reference, "detonation damage effect", &global_damage_reference },
	{ _field_tag_reference, "player melee damage", &global_damage_reference },
	{ _field_tag_reference, "player melee response", &global_damage_reference },
	FIELD_EXPLANATION("melee aim assist", "magnetism angle: the maximum angle that magnetism works at full strength\nmagnetism range: the maximum distance that magnetism works at full strength\nthrottle magnitude: additional throttle to apply towards target when melee-ing w/ magnetism\nthrottle minimum distance: minimum distance to target that throttle magnetism kicks in\nthrottle maximum adjustment angle: maximum angle throttle magnetism will have an effect, relative to the players movement throttle\n"),
	{ _field_struct, "melee aim assist", &melee_aim_assist_struct },
	FIELD_EXPLANATION("melee damage parameters", "damage pyramid angles: defines the frustum from the camera that the melee-attack uses to find targets\ndamage pyramid depth: how far the melee attack searches for a target"),
	{ _field_struct, "melee damage parameters", &melee_damage_parameters_struct },
	FIELD_PAD(4),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_EXPLANATION("zoom", ""),
	FIELD_PAD(2),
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
	FIELD_PAD(8),
	{ _field_real, "AI scariness" },
	FIELD_EXPLANATION("miscellaneous", ""),
	{ _field_real, "weapon power-on time:seconds" },
	{ _field_real, "weapon power-off time:seconds" },
	{ _field_tag_reference, "weapon power-on effect", &weapon_effect_reference },
	{ _field_tag_reference, "weapon power-off effect", &weapon_effect_reference },
	FIELD_PAD(32),
	{ _field_real, "age heat recovery penalty#how much the weapon's heat recovery is penalized as it ages" },
	{ _field_real, "age rate of fire penalty#how much the weapon's rate of fire is penalized as it ages" },
	{ _field_real_fraction, "age misfire start:[0,1]#the age threshold when the weapon begins to misfire" },
	{ _field_real_fraction, "age misfire chance:[0,1]#at age 1.0, the misfire chance per shot" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("interface", ""),
	{ _field_tag_reference, "first person model", &weapon_first_person_model_reference },
	{ _field_tag_reference, "first person animations", &global_animation_graph_reference },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_tag_reference, "pickup sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-in sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-out sound", &global_sound_reference },
	FIELD_PAD(12),
	{ _field_real, "active camo ding#how much to decrease active camo when a round is fired" },
	{ _field_real, "active camo regrowth rate#how fast to increase active camo (per tick) when a round is fired" },
	{ _field_string_id, "handle node#the node that get's attached to the unit's hand" },
	FIELD_EXPLANATION("weapon labels", ""),
	{ _field_string_id, "weapon class" },
	{ _field_string_id, "weapon name" },
	{ _field_enum, "multiplayer weapon type", &weapon_multiplayer_type_enum },
	FIELD_EXPLANATION("more miscellaneous", ""),
	{ _field_enum, "weapon type", &weapon_type_enum },
	{ _field_struct, "tracking", &weapon_tracking_struct },
	{ _field_block, "predicted resources", &predicted_resource_block },
	{ _field_block, "magazines", &magazines },
	FIELD_PAD(12),
	{ _field_block, "new triggers", &weapon_triggers },
	{ _field_block, "barrels", &weapon_barrels },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

static tag_field weapon_fields_v3[] =
{
	FIELD_EXPLANATION("$$$ WEAPON $$$", "All weapons should have 'primary trigger' and 'secondary trigger' markers as appropriate.\nBlurred permutations are called '$primary-blur' and '$secondary-blur'."),
	{ _field_long_flags, "flags", &weapon_flags },
	{ _field_old_string_id, "" },
	{ _field_enum, "secondary trigger mode", &weapon_secondary_trigger_mode_enum },
	{ _field_short_integer, "maximum alternate shots loaded#if the second trigger loads alternate ammunition, this is the maximum number of shots that can be loaded at a time" },
	{ _field_real, "turn on time#how long after being readied it takes this weapon to switch its 'turned_on' attachment to 1.0" },
	FIELD_EXPLANATION("old obsolete export to functions", ""),
	FIELD_PAD(4),
	{ _field_real, "ready time:seconds" },
	{ _field_tag_reference, "ready effect", &weapon_effect_reference },
	{ _field_tag_reference, "ready damage effect", &global_damage_reference },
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
	{ _field_tag_reference, "overheated damage effect", &global_damage_reference },
	{ _field_tag_reference, "detonation", &weapon_effect_reference },
	{ _field_tag_reference, "detonation damage effect", &global_damage_reference },
	{ _field_tag_reference, "player melee damage", &global_damage_reference },
	{ _field_tag_reference, "player melee response", &global_damage_reference },
	FIELD_EXPLANATION("melee aim assist", "magnetism angle: the maximum angle that magnetism works at full strength\nmagnetism range: the maximum distance that magnetism works at full strength\nthrottle magnitude: additional throttle to apply towards target when melee-ing w/ magnetism\nthrottle minimum distance: minimum distance to target that throttle magnetism kicks in\nthrottle maximum adjustment angle: maximum angle throttle magnetism will have an effect, relative to the players movement throttle\n"),
	{ _field_struct, "melee aim assist", &melee_aim_assist_struct },
	FIELD_EXPLANATION("melee damage parameters", "damage pyramid angles: defines the frustum from the camera that the melee-attack uses to find targets\ndamage pyramid depth: how far the melee attack searches for a target"),
	{ _field_struct, "melee damage parameters", &melee_damage_parameters_struct },
	{ _field_char_enum, "melee damage reporting type", &damage_reporting_type_enum },
	FIELD_PAD(3),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_EXPLANATION("zoom", ""),
	FIELD_PAD(2),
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
	FIELD_PAD(8),
	{ _field_real, "AI scariness" },
	FIELD_EXPLANATION("miscellaneous", ""),
	{ _field_real, "weapon power-on time:seconds" },
	{ _field_real, "weapon power-off time:seconds" },
	{ _field_tag_reference, "weapon power-on effect", &weapon_effect_reference },
	{ _field_tag_reference, "weapon power-off effect", &weapon_effect_reference },
	FIELD_PAD(32),
	{ _field_real, "age heat recovery penalty#how much the weapon's heat recovery is penalized as it ages" },
	{ _field_real, "age rate of fire penalty#how much the weapon's rate of fire is penalized as it ages" },
	{ _field_real_fraction, "age misfire start:[0,1]#the age threshold when the weapon begins to misfire" },
	{ _field_real_fraction, "age misfire chance:[0,1]#at age 1.0, the misfire chance per shot" },
	FIELD_PAD(12),
	{ _field_tag_reference, "pickup sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-in sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-out sound", &global_sound_reference },
	{ _field_real, "active camo ding#how much to decrease active camo when a round is fired" },
	{ _field_real, "active camo regrowth rate#how fast to increase active camo (per tick) when a round is fired" },
	{ _field_string_id, "handle node#the node that get's attached to the unit's hand" },
	FIELD_EXPLANATION("weapon labels", ""),
	{ _field_string_id, "weapon class" },
	{ _field_string_id, "weapon name" },
	{ _field_enum, "multiplayer weapon type", &weapon_multiplayer_type_enum },
	FIELD_EXPLANATION("more miscellaneous", ""),
	{ _field_enum, "weapon type", &weapon_type_enum },
	{ _field_struct, "tracking", &weapon_tracking_struct },
	{ _field_struct, "player interface", &weapon_interface_struct },
	{ _field_block, "predicted resources", &predicted_resource_block },
	{ _field_block, "magazines", &magazines },
	FIELD_PAD(12),
	{ _field_block, "new triggers", &weapon_triggers },
	{ _field_block, "barrels", &weapon_barrels },
	FIELD_PAD(8),
	FIELD_PAD(16),
	FIELD_EXPLANATION("first-person movement control", ""),
	{ _field_real, "max movement acceleration" },
	{ _field_real, "max movement velocity" },
	{ _field_real, "max turning acceleration" },
	{ _field_real, "max turning velocity" },
	FIELD_PAD(16),
	{ _field_tag_reference, "deployed vehicle", &weapon_deployed_vehicle_reference },
	FIELD_TERMINATOR
};

static tag_field weapon_fields_v4[] =
{
	FIELD_EXPLANATION("$$$ WEAPON $$$", "All weapons should have 'primary trigger' and 'secondary trigger' markers as appropriate.\nBlurred permutations are called '$primary-blur' and '$secondary-blur'."),
	{ _field_long_flags, "flags", &weapon_flags },
	{ _field_old_string_id, "" },
	{ _field_enum, "secondary trigger mode", &weapon_secondary_trigger_mode_enum },
	{ _field_short_integer, "maximum alternate shots loaded#if the second trigger loads alternate ammunition, this is the maximum number of shots that can be loaded at a time" },
	{ _field_real, "turn on time#how long after being readied it takes this weapon to switch its 'turned_on' attachment to 1.0" },
	FIELD_EXPLANATION("old obsolete export to functions", ""),
	{ _field_real, "ready time:seconds" },
	{ _field_tag_reference, "ready effect", &weapon_effect_reference },
	{ _field_tag_reference, "ready damage effect", &global_damage_reference },
	FIELD_EXPLANATION("heat", ""),
	{ _field_real_fraction, "heat recovery threshold:[0,1]#the heat value a weapon must return to before leaving the overheated state, once it has become overheated in the first place" },
	{ _field_real_fraction, "overheated threshold:[0,1]#the heat value over which a weapon first becomes overheated (should be greater than the heat recovery threshold)" },
	{ _field_real_fraction, "heat detonation threshold:[0,1]#the heat value above which the weapon has a chance of exploding each time it is fired" },
	{ _field_real_fraction, "heat detonation fraction:[0,1]#the percent chance (between 0.0 and 1.0) the weapon will explode when fired over the heat detonation threshold" },
	{ _field_real_fraction, "heat loss per second:[0,1]#the amount of heat lost each second when the weapon is not being fired" },
	{ _field_real_fraction, "heat illumination:[0,1]#the amount of illumination given off when the weapon is overheated" },
	{ _field_real_fraction, "overheated heat loss per second:[0,1]#the amount of heat lost each second when the weapon is not being fired" },
	{ _field_tag_reference, "overheated", &weapon_effect_reference },
	{ _field_tag_reference, "overheated damage effect", &global_damage_reference },
	{ _field_tag_reference, "detonation", &weapon_effect_reference },
	{ _field_tag_reference, "detonation damage effect", &global_damage_reference },
	{ _field_tag_reference, "player melee damage", &global_damage_reference },
	{ _field_tag_reference, "player melee response", &global_damage_reference },
	FIELD_EXPLANATION("melee aim assist", "magnetism angle: the maximum angle that magnetism works at full strength\nmagnetism range: the maximum distance that magnetism works at full strength\nthrottle magnitude: additional throttle to apply towards target when melee-ing w/ magnetism\nthrottle minimum distance: minimum distance to target that throttle magnetism kicks in\nthrottle maximum adjustment angle: maximum angle throttle magnetism will have an effect, relative to the players movement throttle\n"),
	{ _field_struct, "melee aim assist", &melee_aim_assist_struct },
	FIELD_EXPLANATION("melee damage parameters", "damage pyramid angles: defines the frustum from the camera that the melee-attack uses to find targets\ndamage pyramid depth: how far the melee attack searches for a target"),
	{ _field_struct, "melee damage parameters", &melee_damage_parameters_struct },
	{ _field_char_enum, "melee damage reporting type", &damage_reporting_type_enum },
	FIELD_PAD(1),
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
	FIELD_USELESS_PAD(4),
	FIELD_EXPLANATION("AI targeting parameters", ""),
	{ _field_real, "AI scariness" },
	FIELD_EXPLANATION("miscellaneous", ""),
	{ _field_real, "weapon power-on time:seconds" },
	{ _field_real, "weapon power-off time:seconds" },
	{ _field_tag_reference, "weapon power-on effect", &weapon_effect_reference },
	{ _field_tag_reference, "weapon power-off effect", &weapon_effect_reference },
	{ _field_real, "age heat recovery penalty#how much the weapon's heat recovery is penalized as it ages" },
	{ _field_real, "age rate of fire penalty#how much the weapon's rate of fire is penalized as it ages" },
	{ _field_real_fraction, "age misfire start:[0,1]#the age threshold when the weapon begins to misfire" },
	{ _field_real_fraction, "age misfire chance:[0,1]#at age 1.0, the misfire chance per shot" },
	{ _field_tag_reference, "pickup sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-in sound", &global_sound_reference },
	{ _field_tag_reference, "zoom-out sound", &global_sound_reference },
	{ _field_real, "active camo ding#how much to decrease active camo when a round is fired" },
	{ _field_real, "active camo regrowth rate#how fast to increase active camo (per tick) when a round is fired" },
	{ _field_string_id, "handle node#the node that get's attached to the unit's hand" },
	FIELD_EXPLANATION("weapon labels", ""),
	{ _field_string_id, "weapon class" },
	{ _field_string_id, "weapon name" },
	{ _field_enum, "multiplayer weapon type", &weapon_multiplayer_type_enum },
	FIELD_EXPLANATION("more miscellaneous", ""),
	{ _field_enum, "weapon type", &weapon_type_enum },
	{ _field_struct, "tracking", &weapon_tracking_struct },
	{ _field_struct, "player interface", &weapon_interface_struct },
	{ _field_block, "predicted resources", &predicted_resource_block },
	{ _field_block, "magazines", &magazines },
	{ _field_block, "new triggers", &weapon_triggers },
	{ _field_block, "barrels", &weapon_barrels },
	FIELD_PAD(8),
	FIELD_USELESS_PAD(16),
	FIELD_EXPLANATION("first-person movement control", ""),
	{ _field_real, "max movement acceleration" },
	{ _field_real, "max movement velocity" },
	{ _field_real, "max turning acceleration" },
	{ _field_real, "max turning velocity" },
	{ _field_tag_reference, "deployed vehicle", &weapon_deployed_vehicle_reference },
	{ _field_tag_reference, "age effect", &global_effect_reference },
	{ _field_tag_reference, "aged weapon", &global_weapon_reference },
	{ _field_real_vector3d, "first person weapon offset" },
	{ _field_real_vector2d, "first person scope size" },
	FIELD_TERMINATOR
};

static tag_field_set weapon_block_field_sets[] =
{
	TAG_FIELD_SET_FULL(weapon_fields_v1, 0, convert_weapon_definition_v1, NONE, sizeof(_weapon_definition_v1), 0, 0),
	TAG_FIELD_SET_FULL(weapon_fields_v2, 0, convert_weapon_definition_v2, NONE, sizeof(_weapon_definition_v2), 0, 0),
	TAG_FIELD_SET_FULL(weapon_fields_v3, 0, convert_weapon_definition_v3, NONE, sizeof(_weapon_definition_v3), 0, 0),
	TAG_FIELD_SET_FULL(weapon_fields_v4, 0, NULL, NONE, sizeof(_weapon_definition), 0, 0)
};

static TAG_BLOCK_WITH_FIELD_SETS(weapon_block, "weapon", 1, weapon_block_field_sets, weapon_block_postprocess, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(weapon, WEAPON_DEFINITION_TAG, 2, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), ITEM_DEFINITION_TAG, weapon_postprocess, weapon_block);

/* ---------- public code */

real weapon_definition_get_damage_potential(long weapon_definition_index, real *rounds_per_second)
{
	weapon_definition const *weapon_definition = weapon_definition_get(weapon_definition_index);
	weapon_barrel_definition const *barrel_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.barrels, 0, weapon_barrel_definition);
	real damage_potential = 0.0f;

	if (rounds_per_second)
	{
		*rounds_per_second = barrel_definition->final_rate_of_fire;
	}

	if (barrel_definition->projectile.index != NONE)
	{
		projectile_definition const *projectile_definition = projectile_definition_get(barrel_definition->projectile.index);

		if (projectile_definition->projectile.impact_damage.index != NONE)
		{
			s_damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(projectile_definition->projectile.impact_damage.index);

			damage_potential += (damage_effect_definition->damage.damage_lower_bound + damage_effect_definition->damage.damage_upper_bound) / 2.0f;
		}

		if (projectile_definition->projectile.detonation_damage.index != NONE)
		{
			s_damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(projectile_definition->projectile.detonation_damage.index);

			damage_potential += (damage_effect_definition->damage.damage_lower_bound + damage_effect_definition->damage.damage_upper_bound) / 2.0f;
		}
	}

	return damage_potential;
}

/* ---------- private code */

static bool convert_weapon_ammunition_object_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	weapon_ammunition_object_v1 *old_element = (weapon_ammunition_object_v1 *)old_elements;
	weapon_ammunition_object *new_element = (weapon_ammunition_object *)new_elements;

	new_element->rounds = old_element->rounds;
	reassign_tag_reference_and_memory(&new_element->object, &old_element->object);

	return true;
}

static bool convert_weapon_magazine_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	weapon_magazine_definition_v1 *old_element = (weapon_magazine_definition_v1 *)old_elements;
	weapon_magazine_definition *new_element = (weapon_magazine_definition *)new_elements;

	new_element->flags = old_element->flags;
	new_element->rounds_recharged_per_second = old_element->rounds_recharged_per_second;
	new_element->rounds_total_initial = old_element->rounds_total_initial;
	new_element->rounds_total_maximum = old_element->rounds_total_maximum;
	new_element->rounds_loaded_maximum = old_element->rounds_loaded_maximum;
	new_element->reload_time = old_element->reload_time;
	new_element->rounds_reloaded = old_element->rounds_reloaded;
	new_element->chamber_time = old_element->chamber_time;
	new_element->interface_definition = old_element->interface_definition;
	reassign_tag_reference_and_memory(&new_element->reloading_effect, &old_element->reloading_effect);
	reassign_tag_reference_and_memory(&new_element->chambering_effect, &old_element->chambering_effect);
	tag_block_move(&new_element->ammunition_objects, &old_element->ammunition_objects);

	return true;
}

static bool convert_barrel_firing_effect_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	barrel_firing_effect_v1 *old_element = (barrel_firing_effect_v1 *)old_elements;
	barrel_firing_effect *new_element = (barrel_firing_effect *)new_elements;

	new_element->shots_lower_bound = old_element->shots_lower_bound;
	new_element->shots_upper_bound = old_element->shots_upper_bound;
	reassign_tag_reference_and_memory(&new_element->effects[_weapon_barrel_effect_firing_effect], &old_element->effects[_weapon_barrel_effect_firing_effect]);
	reassign_tag_reference_and_memory(&new_element->effects[_weapon_barrel_effect_overheated_effect], &old_element->effects[_weapon_barrel_effect_overheated_effect]);
	reassign_tag_reference_and_memory(&new_element->effects[_weapon_barrel_effect_empty_effect], &old_element->effects[_weapon_barrel_effect_empty_effect]);
	reassign_tag_reference_and_memory(&new_element->damage_effects[_weapon_barrel_effect_firing_effect], &old_element->damage_effects[_weapon_barrel_effect_firing_effect]);
	reassign_tag_reference_and_memory(&new_element->damage_effects[_weapon_barrel_effect_overheated_effect], &old_element->damage_effects[_weapon_barrel_effect_overheated_effect]);
	reassign_tag_reference_and_memory(&new_element->damage_effects[_weapon_barrel_effect_empty_effect], &old_element->damage_effects[_weapon_barrel_effect_empty_effect]);

	return true;
}

static bool convert_weapon_barrel_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	weapon_barrel_definition_v1 *old_element = (weapon_barrel_definition_v1 *)old_elements;
	weapon_barrel_definition *new_element = (weapon_barrel_definition *)new_elements;

	new_element->flags = old_element->flags;
	new_element->initial_rate_of_fire = old_element->initial_rate_of_fire;
	new_element->final_rate_of_fire = old_element->final_rate_of_fire;
	new_element->rate_of_fire_acceleration_time = old_element->rate_of_fire_acceleration_time;
	new_element->rate_of_fire_deceleration_time = old_element->rate_of_fire_deceleration_time;
	new_element->barrel_spin_scale = 0.0f;
	new_element->blurred_rate_of_fire = old_element->blurred_rate_of_fire;
	new_element->minimum_shots_per_fire = old_element->minimum_shots_per_fire;
	new_element->maximum_shots_per_fire = old_element->maximum_shots_per_fire;
	new_element->fire_recovery_time = old_element->fire_recovery_time;
	new_element->soft_recovery_fraction = old_element->soft_recovery_fraction;
	new_element->magazine_index = old_element->magazine_index;
	new_element->rounds_per_shot = old_element->rounds_per_shot;
	new_element->minimum_rounds_loaded_per_shot = old_element->minimum_rounds_loaded_per_shot;
	new_element->rounds_between_tracers = old_element->rounds_between_tracers;
	new_element->barrel_marker_name = old_element->barrel_marker_name;
	new_element->barrel_prediction_type = old_element->barrel_prediction_type;
	new_element->firing_noise = old_element->firing_noise;
	new_element->error_acceleration_time = old_element->error_acceleration_time;
	new_element->error_deceleration_time = old_element->error_deceleration_time;
	new_element->damage_error_lower_bound = old_element->damage_error_lower_bound;
	new_element->damage_error_upper_bound = old_element->damage_error_upper_bound;
	new_element->dual_error_acceleration_time = old_element->dual_error_acceleration_time;
	new_element->dual_error_deceleration_time = old_element->dual_error_deceleration_time;
	new_element->runtime_dual_error_acceleration_rate = old_element->runtime_dual_error_acceleration_rate;
	new_element->runtime_dual_error_deceleration_rate = old_element->runtime_dual_error_deceleration_rate;
	new_element->projectile_dual_error_inner_cone_angle = old_element->projectile_dual_error_inner_cone_angle;
	new_element->projectile_dual_error_angle_lower_bound = old_element->projectile_dual_error_angle_lower_bound;
	new_element->projectile_dual_error_angle_upper_bound = old_element->projectile_dual_error_angle_upper_bound;
	new_element->dual_weapon_damage_scale = old_element->dual_weapon_damage_scale;
	new_element->projectile_distribution_function = old_element->projectile_distribution_function;
	new_element->projectiles_per_shot = old_element->projectiles_per_shot;
	new_element->projectile_distribution_angle = old_element->projectile_distribution_angle;
	new_element->projectile_error_inner_cone_angle = old_element->projectile_error_inner_cone_angle;
	new_element->projectile_error_angle_lower_bound = old_element->projectile_error_angle_lower_bound;
	new_element->projectile_error_angle_upper_bound = old_element->projectile_error_angle_upper_bound;
	new_element->first_person_weapon_offset = old_element->first_person_weapon_offset;
	new_element->damage_effect_reporting_type = old_element->damage_effect_reporting_type;
	reassign_tag_reference_and_memory(&new_element->projectile, &old_element->projectile);
	reassign_tag_reference_and_memory(&new_element->damage_effect, &old_element->damage_effect);
	new_element->ejection_port_recovery_time = old_element->ejection_port_recovery_time;
	new_element->illumination_recovery_time = old_element->illumination_recovery_time;
	new_element->heat_generated_per_round = old_element->heat_generated_per_round;
	new_element->age_generated_per_round = old_element->age_generated_per_round;
	new_element->overloading_time = old_element->overloading_time;
	new_element->initial_angle_change_per_shot = old_element->initial_angle_change_per_shot;
	new_element->final_angle_change_per_shot = old_element->final_angle_change_per_shot;
	new_element->angle_change_acceleration_time = old_element->angle_change_acceleration_time;
	new_element->angle_change_deceleration_time = old_element->angle_change_deceleration_time;
	new_element->angle_change_function = old_element->angle_change_function;
	tag_block_move(&new_element->firing_effects, &old_element->firing_effects);

	return true;
}

static bool convert_weapon_barrel_definition_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	weapon_barrel_definition_v2 *old_element = (weapon_barrel_definition_v2 *)old_elements;
	weapon_barrel_definition *new_element = (weapon_barrel_definition *)new_elements;

	new_element->flags = old_element->flags;
	new_element->initial_rate_of_fire = old_element->initial_rate_of_fire;
	new_element->final_rate_of_fire = old_element->final_rate_of_fire;
	new_element->rate_of_fire_acceleration_time = old_element->rate_of_fire_acceleration_time;
	new_element->rate_of_fire_deceleration_time = old_element->rate_of_fire_deceleration_time;
	new_element->barrel_spin_scale = 0.0f;
	new_element->blurred_rate_of_fire = old_element->blurred_rate_of_fire;
	new_element->minimum_shots_per_fire = old_element->minimum_shots_per_fire;
	new_element->maximum_shots_per_fire = old_element->maximum_shots_per_fire;
	new_element->fire_recovery_time = old_element->fire_recovery_time;
	new_element->soft_recovery_fraction = old_element->soft_recovery_fraction;
	new_element->magazine_index = old_element->magazine_index;
	new_element->rounds_per_shot = old_element->rounds_per_shot;
	new_element->minimum_rounds_loaded_per_shot = old_element->minimum_rounds_loaded_per_shot;
	new_element->rounds_between_tracers = old_element->rounds_between_tracers;
	new_element->barrel_marker_name = old_element->barrel_marker_name;
	new_element->barrel_prediction_type = old_element->barrel_prediction_type;
	new_element->firing_noise = old_element->firing_noise;
	new_element->error_acceleration_time = old_element->error_acceleration_time;
	new_element->error_deceleration_time = old_element->error_deceleration_time;
	new_element->damage_error_lower_bound = old_element->damage_error_lower_bound;
	new_element->damage_error_upper_bound = old_element->damage_error_upper_bound;
	new_element->dual_error_acceleration_time = old_element->dual_error_acceleration_time;
	new_element->dual_error_deceleration_time = old_element->dual_error_deceleration_time;
	new_element->runtime_dual_error_acceleration_rate = old_element->runtime_dual_error_acceleration_rate;
	new_element->runtime_dual_error_deceleration_rate = old_element->runtime_dual_error_deceleration_rate;
	new_element->projectile_dual_error_inner_cone_angle = old_element->projectile_dual_error_inner_cone_angle;
	new_element->projectile_dual_error_angle_lower_bound = old_element->projectile_dual_error_angle_lower_bound;
	new_element->projectile_dual_error_angle_upper_bound = old_element->projectile_dual_error_angle_upper_bound;
	new_element->dual_weapon_damage_scale = old_element->dual_weapon_damage_scale;
	new_element->projectile_distribution_function = old_element->projectile_distribution_function;
	new_element->projectiles_per_shot = old_element->projectiles_per_shot;
	new_element->projectile_distribution_angle = old_element->projectile_distribution_angle;
	new_element->projectile_error_inner_cone_angle = old_element->projectile_error_inner_cone_angle;
	new_element->projectile_error_angle_lower_bound = old_element->projectile_error_angle_lower_bound;
	new_element->projectile_error_angle_upper_bound = old_element->projectile_error_angle_upper_bound;
	new_element->first_person_weapon_offset = old_element->first_person_weapon_offset;
	new_element->damage_effect_reporting_type = old_element->damage_effect_reporting_type;
	reassign_tag_reference_and_memory(&new_element->projectile, &old_element->projectile);
	reassign_tag_reference_and_memory(&new_element->damage_effect, &old_element->damage_effect);
	new_element->ejection_port_recovery_time = old_element->ejection_port_recovery_time;
	new_element->illumination_recovery_time = old_element->illumination_recovery_time;
	new_element->heat_generated_per_round = old_element->heat_generated_per_round;
	new_element->age_generated_per_round = old_element->age_generated_per_round;
	new_element->overloading_time = old_element->overloading_time;
	new_element->initial_angle_change_per_shot = old_element->initial_angle_change_per_shot;
	new_element->final_angle_change_per_shot = old_element->final_angle_change_per_shot;
	new_element->angle_change_acceleration_time = old_element->angle_change_acceleration_time;
	new_element->angle_change_deceleration_time = old_element->angle_change_deceleration_time;
	new_element->angle_change_function = old_element->angle_change_function;
	tag_block_move(&new_element->firing_effects, &old_element->firing_effects);

	return true;
}

static bool convert_weapon_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	weapon_definition_v1 *old_element = (weapon_definition_v1 *)old_elements;
	weapon_definition *new_element = (weapon_definition *)new_elements;
	weapon_first_person_interface_definition *masterchief;
	weapon_first_person_interface_definition *dervish;
	char temp[256];
	char temp2[256];
	char *masterchief_string;

	new_element->object = old_element->object;
	new_element->item = old_element->item;
	new_element->weapon.flags = old_element->weapon.flags;
	new_element->weapon.secondary_trigger_mode = old_element->weapon.secondary_trigger_mode;
	new_element->weapon.maximum_alternate_shots_loaded = old_element->weapon.maximum_alternate_shots_loaded;
	new_element->weapon.ready_time = old_element->weapon.ready_time;
	new_element->weapon.heat_recovery_threshold = old_element->weapon.heat_recovery_threshold;
	new_element->weapon.heat_overheated_threshold = old_element->weapon.heat_overheated_threshold;
	new_element->weapon.heat_detonation_threshold = old_element->weapon.heat_detonation_threshold;
	new_element->weapon.overheated_explosion_fraction = old_element->weapon.overheated_explosion_fraction;
	new_element->weapon.heat_loss_per_second = old_element->weapon.heat_loss_per_second;
	new_element->weapon.heat_illumination = old_element->weapon.heat_illumination;
	new_element->weapon.overheated_heat_loss_per_second = old_element->weapon.overheated_heat_loss_per_second;
	new_element->weapon.melee_aim_assist_parameters = old_element->weapon.melee_aim_assist_parameters;
	new_element->weapon.melee_damage_parameters = old_element->weapon.melee_damage_parameters;
	new_element->weapon.zoom_level_count = old_element->weapon.zoom_level_count;
	new_element->weapon.zoom_magnification_minimum = old_element->weapon.zoom_magnification_minimum;
	new_element->weapon.zoom_magnification_maximum = old_element->weapon.zoom_magnification_maximum;
	new_element->weapon.aim_assist_parameters = old_element->weapon.aim_assist_parameters;
	new_element->weapon.movement_penalty_mode = old_element->weapon.movement_penalty_mode;
	new_element->weapon.forward_movement_penalty = old_element->weapon.forward_movement_penalty;
	new_element->weapon.sideways_movement_penalty = old_element->weapon.sideways_movement_penalty;
	new_element->weapon.scariness = old_element->weapon.scariness;
	new_element->weapon.weapon_power_on_time = old_element->weapon.weapon_power_on_time;
	new_element->weapon.weapon_power_off_time = old_element->weapon.weapon_power_off_time;
	new_element->weapon.age_heat_recovery_penalty = old_element->weapon.age_heat_recovery_penalty;
	new_element->weapon.age_rate_of_fire_penalty = old_element->weapon.age_rate_of_fire_penalty;
	new_element->weapon.age_misfire_start = old_element->weapon.age_misfire_start;
	new_element->weapon.age_misfire_chance = old_element->weapon.age_misfire_chance;
	new_element->weapon.active_camo_ding = old_element->weapon.active_camo_ding;
	new_element->weapon.active_camo_regrowth_rate = old_element->weapon.active_camo_regrowth_rate;
	new_element->weapon.weapon_handle_node = old_element->weapon.weapon_handle_node;
	new_element->weapon.weapon_class_name = old_element->weapon.weapon_class_name;
	new_element->weapon.weapon_name = old_element->weapon.weapon_name;
	new_element->weapon.multiplayer_weapon_type = old_element->weapon.multiplayer_weapon_type;
	new_element->weapon.weapon_type = old_element->weapon.weapon_type;
	tag_block_move(&new_element->weapon.predicted_resources, &old_element->weapon.predicted_resources);
	tag_block_move(&new_element->weapon.magazines, &old_element->weapon.magazines);
	reassign_tag_reference_and_memory(&new_element->weapon.ready_effect, &old_element->weapon.ready_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.pickup_sound, &old_element->weapon.pickup_sound);
	reassign_tag_reference_and_memory(&new_element->weapon.zoom_in_sound, &old_element->weapon.zoom_in_sound);
	reassign_tag_reference_and_memory(&new_element->weapon.zoom_out_sound, &old_element->weapon.zoom_out_sound);
	reassign_tag_reference_and_memory(&new_element->weapon.overheated_effect, &old_element->weapon.overheated_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.detonation_effect, &old_element->weapon.detonation_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.melee_attack_damage, &old_element->weapon.melee_attack_damage);
	reassign_tag_reference_and_memory(&new_element->weapon.melee_attack_response, &old_element->weapon.melee_attack_response);
	reassign_tag_reference_and_memory(&new_element->weapon.weapon_power_on_effect, &old_element->weapon.weapon_power_on_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.weapon_power_off_effect, &old_element->weapon.weapon_power_off_effect);

	tag_block_resize(&new_element->weapon.interface_definition.first_person, 2);
	masterchief = TAG_BLOCK_GET_ELEMENT(&new_element->weapon.interface_definition.first_person, _player_character_type_masterchief, weapon_first_person_interface_definition);
	dervish = TAG_BLOCK_GET_ELEMENT(&new_element->weapon.interface_definition.first_person, _player_character_type_dervish, weapon_first_person_interface_definition);
	reassign_tag_reference_and_memory(&masterchief->model, &old_element->weapon.first_person.model);
	reassign_tag_reference_and_memory(&masterchief->animations, &old_element->weapon.first_person.animations);

	/* the dervish gets the same model, and the animations with his name if there are some of the masterchief */
	tag_reference_copy(&masterchief->model, &dervish->model);
	csnzprintf(temp, sizeof(temp), masterchief->animations.name);
	csnzprintf(temp2, sizeof(temp2), "");
	masterchief_string = strstr(temp, "masterchief");
	if (masterchief_string)
	{
		*masterchief_string = '\0';
		csnzprintf(temp2, sizeof(temp2), "%sdervish%s", temp, masterchief_string + sizeof("masterchief") - 1);
		tag_reference_set(&dervish->animations, masterchief->animations.group_tag, temp2);
	}

	return true;
}

static bool convert_weapon_definition_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	weapon_definition_v2 *old_element = (weapon_definition_v2 *)old_elements;
	weapon_definition *new_element = (weapon_definition *)new_elements;
	weapon_first_person_interface_definition *masterchief;
	weapon_first_person_interface_definition *dervish;
	char masterchief_name[256];
	char dervish_name[256];
	char *masterchief_string;
	long hit_index;

	new_element->object = old_element->object;
	new_element->item = old_element->item;
	new_element->weapon.flags = old_element->weapon.flags;
	new_element->weapon.old_label = old_element->weapon.old_label;
	new_element->weapon.secondary_trigger_mode = old_element->weapon.secondary_trigger_mode;
	new_element->weapon.maximum_alternate_shots_loaded = old_element->weapon.maximum_alternate_shots_loaded;
	new_element->weapon.ready_time = old_element->weapon.ready_time;
	new_element->weapon.heat_recovery_threshold = old_element->weapon.heat_recovery_threshold;
	new_element->weapon.heat_overheated_threshold = old_element->weapon.heat_overheated_threshold;
	new_element->weapon.heat_detonation_threshold = old_element->weapon.heat_detonation_threshold;
	new_element->weapon.overheated_explosion_fraction = old_element->weapon.overheated_explosion_fraction;
	new_element->weapon.heat_loss_per_second = old_element->weapon.heat_loss_per_second;
	new_element->weapon.heat_illumination = old_element->weapon.heat_illumination;
	new_element->weapon.overheated_heat_loss_per_second = old_element->weapon.overheated_heat_loss_per_second;
	new_element->weapon.melee_aim_assist_parameters = old_element->weapon.melee_aim_assist_parameters;
	new_element->weapon.zoom_level_count = old_element->weapon.zoom_level_count;
	new_element->weapon.zoom_magnification_minimum = old_element->weapon.zoom_magnification_minimum;
	new_element->weapon.zoom_magnification_maximum = old_element->weapon.zoom_magnification_maximum;
	new_element->weapon.aim_assist_parameters = old_element->weapon.aim_assist_parameters;
	new_element->weapon.movement_penalty_mode = old_element->weapon.movement_penalty_mode;
	new_element->weapon.forward_movement_penalty = old_element->weapon.forward_movement_penalty;
	new_element->weapon.sideways_movement_penalty = old_element->weapon.sideways_movement_penalty;
	new_element->weapon.scariness = old_element->weapon.scariness;
	new_element->weapon.weapon_power_on_time = old_element->weapon.weapon_power_on_time;
	new_element->weapon.weapon_power_off_time = old_element->weapon.weapon_power_off_time;
	new_element->weapon.age_heat_recovery_penalty = old_element->weapon.age_heat_recovery_penalty;
	new_element->weapon.age_rate_of_fire_penalty = old_element->weapon.age_rate_of_fire_penalty;
	new_element->weapon.age_misfire_start = old_element->weapon.age_misfire_start;
	new_element->weapon.age_misfire_chance = old_element->weapon.age_misfire_chance;
	new_element->weapon.active_camo_ding = old_element->weapon.active_camo_ding;
	new_element->weapon.active_camo_regrowth_rate = old_element->weapon.active_camo_regrowth_rate;
	new_element->weapon.weapon_handle_node = old_element->weapon.weapon_handle_node;
	new_element->weapon.weapon_class_name = old_element->weapon.weapon_class_name;
	new_element->weapon.weapon_name = old_element->weapon.weapon_name;
	new_element->weapon.multiplayer_weapon_type = old_element->weapon.multiplayer_weapon_type;
	new_element->weapon.weapon_type = old_element->weapon.weapon_type;
	new_element->weapon.weapon_tracking_type = old_element->weapon.weapon_tracking_type;
	new_element->weapon.runtime_weapon_power_on_velocity = old_element->weapon.runtime_weapon_power_on_velocity;
	new_element->weapon.runtime_weapon_power_off_velocity = old_element->weapon.runtime_weapon_power_off_velocity;
	tag_block_move(&new_element->weapon.predicted_resources, &old_element->weapon.predicted_resources);
	tag_block_move(&new_element->weapon.magazines, &old_element->weapon.magazines);
	tag_block_move(&new_element->weapon.triggers, &old_element->weapon.triggers);
	tag_block_move(&new_element->weapon.barrels, &old_element->weapon.barrels);
	reassign_tag_reference_and_memory(&new_element->weapon.ready_effect, &old_element->weapon.ready_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.ready_damage_effect, &old_element->weapon.ready_damage_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.pickup_sound, &old_element->weapon.pickup_sound);
	reassign_tag_reference_and_memory(&new_element->weapon.zoom_in_sound, &old_element->weapon.zoom_in_sound);
	reassign_tag_reference_and_memory(&new_element->weapon.zoom_out_sound, &old_element->weapon.zoom_out_sound);
	reassign_tag_reference_and_memory(&new_element->weapon.overheated_effect, &old_element->weapon.overheated_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.overheated_damage_effect, &old_element->weapon.overheated_damage_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.detonation_effect, &old_element->weapon.detonation_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.detonation_damage_effect, &old_element->weapon.detonation_damage_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.melee_attack_damage, &old_element->weapon.melee_attack_damage);
	reassign_tag_reference_and_memory(&new_element->weapon.melee_attack_response, &old_element->weapon.melee_attack_response);
	reassign_tag_reference_and_memory(&new_element->weapon.weapon_power_on_effect, &old_element->weapon.weapon_power_on_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.weapon_power_off_effect, &old_element->weapon.weapon_power_off_effect);
	new_element->weapon.melee_damage_parameters.damage_pyramid_angles.yaw = old_element->weapon.melee_damage_parameters.damage_pyramid_angles.yaw;
	new_element->weapon.melee_damage_parameters.damage_pyramid_angles.pitch = old_element->weapon.melee_damage_parameters.damage_pyramid_angles.pitch;
	new_element->weapon.melee_damage_parameters.damage_pyramid_angles = old_element->weapon.melee_damage_parameters.damage_pyramid_angles;
	new_element->weapon.melee_damage_parameters.damage_pyramid_depth = old_element->weapon.melee_damage_parameters.damage_pyramid_depth;
	reassign_tag_reference_and_memory(&new_element->weapon.melee_damage_parameters.melee_lunge_damage_effects.damage_effect, &old_element->weapon.melee_damage_parameters.melee_lunge_damage_effects.damage_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.melee_damage_parameters.melee_lunge_damage_effects.response_effect, &old_element->weapon.melee_damage_parameters.melee_lunge_damage_effects.response_effect);
	for (hit_index = 0; hit_index < k_max_melee_combo_hits; hit_index++)
	{
		reassign_tag_reference_and_memory(
			&new_element->weapon.melee_damage_parameters.combo_damage_effects[hit_index].damage_effect,
			&old_element->weapon.melee_damage_parameters.combo_damage_effects[hit_index].damage_effect);
		reassign_tag_reference_and_memory(
			&new_element->weapon.melee_damage_parameters.combo_damage_effects[hit_index].response_effect,
			&old_element->weapon.melee_damage_parameters.combo_damage_effects[hit_index].response_effect);
	}

	tag_block_resize(&new_element->weapon.interface_definition.first_person, 2);
	masterchief = TAG_BLOCK_GET_ELEMENT(&new_element->weapon.interface_definition.first_person, _player_character_type_masterchief, weapon_first_person_interface_definition);
	dervish = TAG_BLOCK_GET_ELEMENT(&new_element->weapon.interface_definition.first_person, _player_character_type_dervish, weapon_first_person_interface_definition);
	reassign_tag_reference_and_memory(&masterchief->model, &old_element->weapon.first_person.model);
	reassign_tag_reference_and_memory(&masterchief->animations, &old_element->weapon.first_person.animations);

	/* the dervish gets the same model, and the animations with his name if there are some of the masterchief */
	tag_reference_copy(&masterchief->model, &dervish->model);
	csnzprintf(masterchief_name, sizeof(masterchief_name), masterchief->animations.name);
	csnzprintf(dervish_name, sizeof(dervish_name), "");
	masterchief_string = strstr(masterchief_name, "masterchief");
	if (masterchief_string)
	{
		*masterchief_string = '\0';
		csnzprintf(dervish_name, sizeof(dervish_name), "%sdervish%s", masterchief_name, masterchief_string + sizeof("masterchief") - 1);
		tag_reference_set(&dervish->animations, masterchief->animations.group_tag, dervish_name);
	}

	return true;
}

static bool convert_weapon_definition_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	weapon_definition_v3 *old_element = (weapon_definition_v3 *)old_elements;
	weapon_definition *new_element = (weapon_definition *)new_elements;

	new_element->object = old_element->object;
	new_element->item = old_element->item;
	new_element->weapon.flags = old_element->weapon.flags;
	new_element->weapon.old_label = old_element->weapon.old_label;
	new_element->weapon.secondary_trigger_mode = old_element->weapon.secondary_trigger_mode;
	new_element->weapon.maximum_alternate_shots_loaded = old_element->weapon.maximum_alternate_shots_loaded;
	new_element->weapon.turn_on_time = old_element->weapon.turn_on_time;
	new_element->weapon.ready_time = old_element->weapon.ready_time;
	reassign_tag_reference_and_memory(&new_element->weapon.ready_effect, &old_element->weapon.ready_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.ready_damage_effect, &old_element->weapon.ready_damage_effect);
	new_element->weapon.heat_recovery_threshold = old_element->weapon.heat_recovery_threshold;
	new_element->weapon.heat_overheated_threshold = old_element->weapon.heat_overheated_threshold;
	new_element->weapon.heat_detonation_threshold = old_element->weapon.heat_detonation_threshold;
	new_element->weapon.overheated_explosion_fraction = old_element->weapon.overheated_explosion_fraction;
	new_element->weapon.heat_loss_per_second = old_element->weapon.heat_loss_per_second;
	new_element->weapon.heat_illumination = old_element->weapon.heat_illumination;
	new_element->weapon.overheated_heat_loss_per_second = old_element->weapon.overheated_heat_loss_per_second;
	reassign_tag_reference_and_memory(&new_element->weapon.overheated_effect, &old_element->weapon.overheated_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.overheated_damage_effect, &old_element->weapon.overheated_damage_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.detonation_effect, &old_element->weapon.detonation_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.detonation_damage_effect, &old_element->weapon.detonation_damage_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.melee_attack_damage, &old_element->weapon.melee_attack_damage);
	reassign_tag_reference_and_memory(&new_element->weapon.melee_attack_response, &old_element->weapon.melee_attack_response);
	new_element->weapon.melee_aim_assist_parameters = old_element->weapon.melee_aim_assist_parameters;
	new_element->weapon.melee_damage_parameters = old_element->weapon.melee_damage_parameters;
	new_element->weapon.melee_damage_reporting_type = old_element->weapon.melee_damage_reporting_type;
	new_element->weapon.zoom_level_count = old_element->weapon.zoom_level_count;
	new_element->weapon.zoom_magnification_minimum = old_element->weapon.zoom_magnification_minimum;
	new_element->weapon.zoom_magnification_maximum = old_element->weapon.zoom_magnification_maximum;
	new_element->weapon.aim_assist_parameters = old_element->weapon.aim_assist_parameters;
	new_element->weapon.movement_penalty_mode = old_element->weapon.movement_penalty_mode;
	new_element->weapon.forward_movement_penalty = old_element->weapon.forward_movement_penalty;
	new_element->weapon.sideways_movement_penalty = old_element->weapon.sideways_movement_penalty;
	new_element->weapon.scariness = old_element->weapon.scariness;
	new_element->weapon.weapon_power_on_time = old_element->weapon.weapon_power_on_time;
	new_element->weapon.weapon_power_off_time = old_element->weapon.weapon_power_off_time;
	reassign_tag_reference_and_memory(&new_element->weapon.weapon_power_on_effect, &old_element->weapon.weapon_power_on_effect);
	reassign_tag_reference_and_memory(&new_element->weapon.weapon_power_off_effect, &old_element->weapon.weapon_power_off_effect);
	new_element->weapon.age_heat_recovery_penalty = old_element->weapon.age_heat_recovery_penalty;
	new_element->weapon.age_rate_of_fire_penalty = old_element->weapon.age_rate_of_fire_penalty;
	new_element->weapon.age_misfire_start = old_element->weapon.age_misfire_start;
	new_element->weapon.age_misfire_chance = old_element->weapon.age_misfire_chance;
	reassign_tag_reference_and_memory(&new_element->weapon.pickup_sound, &old_element->weapon.pickup_sound);
	reassign_tag_reference_and_memory(&new_element->weapon.zoom_in_sound, &old_element->weapon.zoom_in_sound);
	reassign_tag_reference_and_memory(&new_element->weapon.zoom_out_sound, &old_element->weapon.zoom_out_sound);
	new_element->weapon.active_camo_ding = old_element->weapon.active_camo_ding;
	new_element->weapon.active_camo_regrowth_rate = old_element->weapon.active_camo_regrowth_rate;
	new_element->weapon.weapon_handle_node = old_element->weapon.weapon_handle_node;
	new_element->weapon.weapon_class_name = old_element->weapon.weapon_class_name;
	new_element->weapon.weapon_name = old_element->weapon.weapon_name;
	new_element->weapon.multiplayer_weapon_type = old_element->weapon.multiplayer_weapon_type;
	new_element->weapon.weapon_type = old_element->weapon.weapon_type;
	new_element->weapon.weapon_tracking_type = old_element->weapon.weapon_tracking_type;
	new_element->weapon.interface_definition = old_element->weapon.interface_definition;
	tag_block_move(&new_element->weapon.predicted_resources, &old_element->weapon.predicted_resources);
	tag_block_move(&new_element->weapon.magazines, &old_element->weapon.magazines);
	tag_block_move(&new_element->weapon.triggers, &old_element->weapon.triggers);
	tag_block_move(&new_element->weapon.barrels, &old_element->weapon.barrels);
	new_element->weapon.first_person_movement_max_acceleration = old_element->weapon.first_person_movement_max_acceleration;
	new_element->weapon.first_person_movement_max_velocity = old_element->weapon.first_person_movement_max_velocity;
	new_element->weapon.first_person_turning_max_acceleration = old_element->weapon.first_person_turning_max_acceleration;
	new_element->weapon.first_person_turning_max_velocity = old_element->weapon.first_person_turning_max_velocity;
	reassign_tag_reference_and_memory(&new_element->weapon.deployed_vehicle, &old_element->weapon.deployed_vehicle);

	return true;
}

static char *weapon_trigger_format(long tag_index, tag_block *block, long trigger_index, char *string, long string_size)
{
	static char const *trigger_names[k_weapon_trigger_count] =
	{
		"primary",
		"secondary"
	};

	match_assert(THIS_FILE, 2908, trigger_index>=0 && trigger_index<k_weapon_trigger_count);

	return csstrnzcpy(string, trigger_names[trigger_index], string_size);
}

static char *weapon_barrel_format(long tag_index, tag_block *block, long barrel_index, char *string, long string_size)
{
	static char const *barrel_names[k_weapon_barrel_count] =
	{
		"primary",
		"secondary"
	};

	match_assert(THIS_FILE, 2926, barrel_index>=0 && barrel_index<k_weapon_barrel_count);

	return csstrnzcpy(string, barrel_names[barrel_index], string_size);
}

static char *weapon_magazine_format(long tag_index, tag_block *block, long magazine_index, char *string, long string_size)
{
	static char const *magazine_names[MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON] =
	{
		"primary",
		"secondary"
	};

	match_assert(THIS_FILE, 2944, magazine_index>=0 && magazine_index<MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON);

	return csstrnzcpy(string, magazine_names[magazine_index], string_size);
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

static bool weapon_postprocess(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		weapon_definition *weapon = weapon_definition_get(tag_index);
		long first_person_count = weapon->weapon.interface_definition.first_person.count;
		long first_person_index;

		/* a cache file has only the hands and animations of the characters that its scenario needs */
		if (g_cache_file_build_in_progress && first_person_count >= 2)
		{
			weapon_first_person_interface_definition *masterchief = TAG_BLOCK_GET_ELEMENT(&weapon->weapon.interface_definition.first_person, _player_character_type_masterchief, weapon_first_person_interface_definition);
			weapon_first_person_interface_definition *dervish = TAG_BLOCK_GET_ELEMENT(&weapon->weapon.interface_definition.first_person, _player_character_type_dervish, weapon_first_person_interface_definition);

			if (!global_scenario_load_masterchief && !global_scenario_load_multiplayer_characters)
			{
				tag_reference_set(&masterchief->model, RENDER_MODEL_DEFINITION_TAG, "");
				tag_reference_set(&masterchief->animations, MODEL_ANIMATION_GRAPH_TAG, "");
			}

			if (!global_scenario_load_dervish && !global_scenario_load_multiplayer_characters)
			{
				tag_reference_set(&dervish->model, RENDER_MODEL_DEFINITION_TAG, "");
				tag_reference_set(&dervish->animations, MODEL_ANIMATION_GRAPH_TAG, "");
			}
		}

		for (first_person_index = 0; first_person_index < first_person_count; first_person_index++)
		{
			weapon_first_person_interface_definition *first_person = TAG_BLOCK_GET_ELEMENT(&weapon->weapon.interface_definition.first_person, first_person_index, weapon_first_person_interface_definition);

			resolve_tag_reference(&first_person->model);
			resolve_tag_reference(&first_person->animations);
		}
	}

	return true;
}

static bool weapon_block_postprocess(long tag_index, void *element, bool for_editing)
{
	weapon_definition *weapon = (weapon_definition *)element;

	if (!for_editing)
	{
		short magazine_index;
		short barrel_index;

		for (magazine_index = 0; magazine_index < weapon->weapon.magazines.count; magazine_index++)
		{
			weapon_magazine_definition *magazine = TAG_BLOCK_GET_ELEMENT(&weapon->weapon.magazines, magazine_index, weapon_magazine_definition);

			if (magazine->rounds_reloaded < 0)
			{
				magazine->rounds_reloaded = magazine->rounds_loaded_maximum;
			}

			magazine->rounds_loaded_maximum = MAX(0, magazine->rounds_loaded_maximum);
			magazine->rounds_total_maximum = MAX(magazine->rounds_total_maximum, magazine->rounds_loaded_maximum);
			magazine->rounds_inventory_maximum = magazine->rounds_total_maximum - magazine->rounds_loaded_maximum;
			magazine->rounds_total_initial = MIN(magazine->rounds_total_initial, magazine->rounds_total_maximum);
		}

		weapon->weapon.zoom_level_count = PIN(weapon->weapon.zoom_level_count, 0, k_maximum_weapon_zoom_levels);

		if (weapon->weapon.active_camo_ding == 0.0f)
		{
			weapon->weapon.active_camo_ding = 0.1f;
		}

		weapon->weapon.runtime_weapon_power_on_velocity = weapon->weapon.weapon_power_on_time == 0.0f ? 1.0f : 1.0f / weapon->weapon.weapon_power_on_time;
		weapon->weapon.runtime_weapon_power_off_velocity = weapon->weapon.weapon_power_off_time == 0.0f ? 1.0f : 1.0f / weapon->weapon.weapon_power_off_time;

		for (barrel_index = 0; barrel_index < weapon->weapon.barrels.count; barrel_index++)
		{
			weapon_barrel_definition *barrel = TAG_BLOCK_GET_ELEMENT(&weapon->weapon.barrels, barrel_index, weapon_barrel_definition);

			if (barrel->magazine_index < 0 || barrel->magazine_index >= weapon->weapon.magazines.count)
			{
				barrel->magazine_index = NONE;
			}

			if (barrel->projectiles_per_shot == 0)
			{
				barrel->projectiles_per_shot = 1;
			}

			barrel->runtime_ejection_port_recovery_rate = TIME_TO_RATE(barrel->ejection_port_recovery_time);
			barrel->runtime_illumination_recovery_rate = TIME_TO_RATE(barrel->illumination_recovery_time);
			barrel->runtime_rate_of_fire_acceleration_rate = TIME_TO_RATE(barrel->rate_of_fire_acceleration_time);
			barrel->runtime_rate_of_fire_deceleration_rate = TIME_TO_RATE(barrel->rate_of_fire_deceleration_time);
			barrel->runtime_error_acceleration_rate = TIME_TO_RATE(barrel->error_acceleration_time);
			barrel->runtime_error_deceleration_rate = TIME_TO_RATE(barrel->error_deceleration_time);
			barrel->runtime_dual_error_acceleration_rate = TIME_TO_RATE(barrel->dual_error_acceleration_time);
			barrel->runtime_dual_error_deceleration_rate = TIME_TO_RATE(barrel->dual_error_deceleration_time);
			barrel->runtime_angle_change_acceleration_rate = TIME_TO_RATE(barrel->angle_change_acceleration_time);
			barrel->runtime_angle_change_deceleration_rate = TIME_TO_RATE(barrel->angle_change_deceleration_time);
		}
	}

	return true;
}
