#ifndef __CHARACTER_DEFINITIONS_H__
#define __CHARACTER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_character_general_swarm_bit = 0,
	_character_general_flying_bit,
	k_character_general_flags_count
};

enum
{
	_character_perception_see_in_darkness_bit = 0,
	k_character_perception_flags_count
};

enum
{
	_character_movement_allow_movement_danger_crouching_bit = 0,
	k_character_movement_flags_count
};

enum
{
	_actor_special_fire_mode_none = 0,
	_actor_special_fire_mode_overcharge,
	_actor_special_fire_mode_secondary,
	NUMBER_OF_ACTOR_SPECIAL_FIRE_MODES
};

enum
{
	_actor_special_fire_situation_never = 0,
	_actor_special_fire_situation_enemy_visible,
	_actor_special_fire_situation_enemy_out_of_sight,
	_actor_special_fire_situation_strafing,
	NUMBER_OF_ACTOR_SPECIAL_FIRE_SITUATIONS
};

enum
{
	_character_grenade_stimulus_never = 0,
	_character_grenade_stimulus_visible_target,
	_character_grenade_stimulus_seek_cover,
	NUMBER_OF_CHARACTER_GRENADE_STIMULUS_TYPES
};

/* ---------- macros */

#define character_definition_get(index) ((struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, index))

/* ---------- types */

struct character_general_properties
{
	unsigned long flags;
	short type;
	short pad6;
	unsigned long unused8[25];
	real scariness;
};

struct character_vitality_properties
{
	unsigned long flags;
	real body_vitality;
	real shield_vitality;
	unsigned long unusedC[3];
	real soft_ping_threshold_with_shields;
	real soft_ping_threshold_no_shields;
	real soft_ping_minimum_interrupt_time;
	unsigned long unused24;
	real hard_ping_threshold_with_shields;
	real hard_ping_threshold_no_shields;
	real hard_ping_minimum_interrupt_time;
	unsigned long unused34;
	real current_damage_decay_delay;
	real current_damage_decay_time;
	real runtime_current_damage_decay_rate;
	real runtime_current_damage_decay_delay;
	real recent_damage_decay_delay;
	real recent_damage_decay_time;
	real runtime_recent_damage_decay_rate;
	real runtime_recent_damage_decay_delay;
	real shield_recharge_delay_time;
	real shield_recharge_time;
	real ai_stun_threshold;
	real ai_stun_time_min;
	real ai_stun_time_max;
};

struct character_perception_properties
{
	unsigned long flags;
	real maximum_vision_distance;
	real central_vision_angle;
	real maximum_vision_angle;
	unsigned long unused;
	real peripheral_vision_angle;
	real peripheral_distance;
	unsigned long unused4;
	real_vector3d gun_offset_stand;
	real_vector3d gun_offset_crouch;
	real hearing_distance;
	real notice_projectile_chance;
	real notice_vehicle_chance;
	unsigned long unused2[2];
	real combat_awareness_time;
	real guard_awareness_time;
	real non_combat_awareness_time;
	real runtime_awareness_delta_combat;
	real runtime_awareness_delta_guard;
	real runtime_awareness_delta_non_combat;
};

struct character_look_properties
{
	real_euler_angles2d maximum_aiming_deviation;
	real_euler_angles2d maximum_looking_deviation;
	real_euler_angles2d runtime_maximum_aiming_deviation_cosine;
	real_euler_angles2d runtime_maximum_looking_deviation_cosine;
	real noncombat_looking_delta_angles[2];
	real combat_looking_delta_angles[2];
	real noncombat_looking_times[2];
	real noncombat_aiming_times[2];
	real combat_looking_times[2];
	real combat_aiming_times[2];
};

struct character_movement_properties
{
	unsigned long flags;
	real pathfinding_radius;
	unsigned long unused8[6];
	real grenade_dive_chance;
};

struct character_engage_properties
{
	unsigned long unused0;
	unsigned long unused4[4];
	real crouch_danger_threshold;
	real stand_danger_threshold;
};

struct character_evasion_properties
{
	unsigned long unused0;
	real evasion_danger_threshold_attacking;
	real evasion_delay_timer;
	real evasion_chance;
	real runtime_evasion_chance_per_tick;
};

struct character_cover_properties
{
	unsigned long flags;
	real hide_time_lower_bound;
	real hide_time_upper_bound;
	real hide_target_not_visible_time;
	real cover_vitality_threshold;
	real shield_fraction_hide;
	real cover_check_delay;
	real shield_fraction_emerge_attack;
	real cover_danger_threshold;
	real cover_danger_upper_threshold;
	real cover_chance_lower_bound;
	real cover_chance_upper_bound;
	unsigned long unused30[6];
};

struct character_search_properties
{
	unsigned long flags;
	unsigned long unused4[6];
	real search_time_lower_bound;
	real search_time_upper_bound;
	unsigned long unused24[6];
	real uncover_distance_min;
	real uncover_distance_max;
};

struct character_presearch_properties
{
	unsigned long flags;
	unsigned long unused4[6];
	real min_presearch_time;
	real max_presearch_time;
	real min_certainty_radius;
	real max_uncover_distance;
};

/* the game still has the old name of this structure */
#ifdef _XBOX
#define character_burst_geometry actor_burst_geometry
#endif

struct character_burst_geometry
{
	real burst_origin_radius;
	real burst_origin_angle;
	real burst_return_length_lower_bound;
	real burst_return_length_upper_bound;
	real burst_return_angle;
	real burst_duration_lower_bound;
	real burst_duration_upper_bound;
	real burst_separation_lower_bound;
	real burst_separation_upper_bound;
	real burst_maximum_angular_velocity;
	unsigned long unused;
};

struct actor_firing_pattern
{
	real burst_duration_modifier;
	real burst_separation_modifier;
	real rate_of_fire_modifier;
	real error_angle_modifier;
	unsigned long unused[2];
};

struct character_weapon_properties
{
	unsigned long flags;
	tag_reference weapon;
	real maximum_firing_range;
	real rate_of_fire;
	real projectile_error_angle;
	real first_burst_delay_lower_bound;
	real first_burst_delay_upper_bound;
	real surprise_delay_time;
	real surprise_wildfire_time;
	real death_wildfire_chance;
	real death_wildfire_time;
	real normal_combat_range_lower_bound;
	real normal_combat_range_upper_bound;
	real_vector3d gun_offset_stand;
	real_vector3d gun_offset_crouch;
	real target_track_fraction;
	real target_lead_fraction;
	real weapon_damage_modifier;
	real damage_per_second;
	character_burst_geometry burst_geometry;
	real special_damage_modifier;
	real special_projectile_error;
	real weapon_super_ballistic_range;
	real weapon_bombardment_range;
	short special_fire_mode;
	short special_fire_situation;
	real special_fire_chance;
	real special_fire_delay;
	unsigned long unusedB0[6];
	real weapon_loaded_lower_bound;
	real weapon_loaded_upper_bound;
	short weapon_ammo_lower_bound;
	short weapon_ammo_upper_bound;
};

struct character_grenade_properties
{
	unsigned long flags;
	short grenade_type;
	short trajectory_type;
	short pad8;
	short minimum_enemy_count;
	real enemy_radius;
	real grenade_unused;
	real grenade_maximum_velocity;
	real grenade_range_lower_bound;
	real grenade_range_upper_bound;
	real collateral_damage_radius;
	real throw_grenade_chance;
	real throw_grenade_delay;
	real encounter_grenade_timeout;
	unsigned long unused[4];
	short grenades_lower_bound;
	short grenades_upper_bound;
	real dont_drop_grenades_chance;
};

struct character_definition
{
	unsigned long flags;
	unsigned long unused4[6];
	tag_reference parent_reference;
	tag_reference unit_reference;
	tag_reference style_reference;
	tag_reference actor_variant_reference;
	tag_reference major_character_reference;
	string_id variant_name;
	unsigned long unused70[19];
	tag_block general;
	unsigned long unusedC8[3];
	tag_block vitality;
	tag_block perception;
	unsigned long unusedEC[3];
	tag_block look;
	tag_block movement;
	tag_block engage;
	tag_block evasion;
	tag_block cover;
	tag_block search;
	tag_block presearch;
	tag_block weapon;
	unsigned long unused158[6];
	tag_block grenades;
};

/* ---------- prototypes/CHARACTER_DEFINITIONS.CPP */

character_general_properties *character_definition_general_properties_get(long character_definition_index);
character_vitality_properties *character_definition_vitality_properties_get(long character_definition_index);
character_perception_properties *character_definition_perception_properties_get(long character_definition_index);
character_movement_properties *character_definition_movement_properties_get(long character_definition_index);
character_engage_properties *character_definition_engage_properties_get(long actor_index, long character_definition_index);
character_evasion_properties *character_definition_evasion_properties_get(long actor_index, long character_definition_index);
character_cover_properties *character_definition_cover_properties_get(long actor_index, long character_definition_index);
character_search_properties *character_definition_search_properties_get(long actor_index, long character_definition_index);
character_presearch_properties *character_definition_presearch_properties_get(long actor_index, long character_definition_index);
character_look_properties *character_definition_look_properties_get(long character_definition_index);
character_weapon_properties *actor_weapon_properties_get(long actor_index);
character_weapon_properties *character_weapon_properties_get(long actor_index, long weapon_definition_index);
character_grenade_properties *actor_grenade_properties_get(long actor_index);
character_grenade_properties *character_grenade_properties_get(long character_definition_index, short type);

/* ---------- globals */

#ifdef TAG_BUILD
extern enum_definition global_ai_grenade_type_enum;
#endif

#endif // __CHARACTER_DEFINITIONS_H__
