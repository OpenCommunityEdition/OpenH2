#ifndef __CHARACTER_DEFINITIONS_H__
#define __CHARACTER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_character_general_swarm_bit = 0,
	_character_general_flying_bit,
	_character_general_dual_wields_bit,
	_character_general_gravemind_bit,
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
	_character_movement_disallow_sidestep_bit,
	_character_movement_combat_near_friends_bit,
	_character_movement_path_segment_hop_bit,
	_character_movement_perch_bit,
	_character_movement_has_flying_mode_bit,
	_character_movement_disallow_crouch_bit,
	k_character_movement_flags_count
};

enum
{
	_movement_hint_vault_step_bit = 0,
	_movement_hint_vault_crouch_bit,
	_movement_hint_mount_step_bit = 5,
	_movement_hint_mount_crouch_bit,
	_movement_hint_mount_stand_bit,
	_movement_hint_hoist_step_bit = 10,
	_movement_hint_hoist_crouch_bit,
	_movement_hint_hoist_stand_bit
};

enum
{
	_character_jump_none = 0,
	_character_jump_down,
	_character_jump_step,
	_character_jump_crouch,
	_character_jump_stand,
	_character_jump_storey,
	_character_jump_tower,
	_character_jump_infinite,
	k_character_jump_count
};

enum
{
	_character_engage_perch_bit = 0,
	_character_engage_fight_constant_movement_bit,
	_character_engage_flight_fight_constant_movement_bit,
	k_character_engage_flags_count
};

enum
{
	_character_search_crouch_on_investigate_bit = 0,
	_character_search_walk_on_pursuit_bit,
	k_character_search_flags_count
};

enum
{
	_character_charge_offhand_melee_bit = 0,
	_character_charge_berserk_when_charge_bit,
	k_character_charge_flags_count
};

enum
{
	_character_boarding_airborne_bit = 0,
	k_character_boarding_flags_count
};

enum
{
	_character_weapon_burst_inhibits_movement_bit = 0,
	_character_weapon_crouch_to_shoot_bit,
	_character_weapon_use_extended_safe_to_save_range_bit,
	k_character_weapon_flags_count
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
	_character_vehicle_passengers_adopt_original_squad_bit = 0
};

/* ---------- macros */

#define character_definition_get(index) ((struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, index))

/* ---------- types */

struct character_variant
{
	string_id variant_name;
	short variant_index;
	short pad0;
	string_id dialogue_variant;
};

struct character_general_properties
{
	unsigned long flags;
	short type;
	byte pad6[0x2];
	real scariness;
};

struct character_placement_properties
{
	unsigned long flags;
	real few_upgrade_chance[4];
	real normal_upgrade_chance[4];
	real many_upgrade_chance[4];
};

struct character_vitality_properties
{
	unsigned long flags;
	real body_vitality;
	real shield_vitality;
	real body_vitality_legendary;
	real shield_vitality_legendary;
	real body_recharge_fraction;
	real soft_ping_with_shields_threshold;
	real soft_ping_no_shields_threshold;
	real soft_ping_minimum_interrupt_time;
	real hard_ping_with_shields_threshold;
	real hard_ping_no_shields_threshold;
	real hard_ping_minimum_interrupt_time;
	real current_damage_decay_delay;
	real current_damage_decay_time;
	real recent_damage_decay_delay;
	real recent_damage_decay_time;
	real body_stun_time;
	real body_recharge_time;
	real shield_stun_time;
	real shield_recharge_time;
	real ai_stun_threshold;
	real ai_stun_time_min;
	real ai_stun_time_max;
	real extended_shield_damage_threshold;
	real extended_body_damage_threshold;
	real suicide_radius;
	real runtime_body_recharge_velocity;
	real runtime_shield_recharge_velocity;
};

struct character_perception_properties
{
	unsigned long flags;
	real maximum_vision_distance;
	real central_vision_angle;
	real maximum_vision_angle;
	real peripheral_vision_angle;
	real peripheral_distance;
	real hearing_distance;
	real notice_projectile_chance;
	real notice_vehicle_chance;
	real awareness_time_slow;
	real awareness_time_default;
	real awareness_time_fast;
	real first_acknowledgement_surprise_distance;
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
	real destination_radius;
	real grenade_dive_chance;
	short obstacle_leap_size_min;
	short obstacle_leap_size_max;
	short obstacle_ignore_size;
	short obstacle_smashable_size;
	short obstacle_vaultable_size_DEPRECATED;
	short jump_height;
	unsigned long movement_hint_flags;
	real throttle_scale;
};

struct character_swarm_properties
{
	short scatter_num_killed;
	short pad1;
	real scatter_radius;
	real scatter_time;
	real hound_min_distance;
	real hound_max_distance;
	real perlin_offset_scale;
	real perlin_offset_period_min;
	real perlin_offset_period_max;
	real perlin_idle_movement_threshold;
	real perlin_combat_movement_threshold;
};

struct character_ready_properties
{
	real ready_time_lower_bounds;
	real ready_time_upper_bounds;
};

struct character_engage_properties
{
	unsigned long flags;
	real crouch_danger_threshold;
	real stand_danger_threshold;
	real fight_move_danger_threshold;
};

struct character_charge_properties
{
	unsigned long flags;
	real melee_consider_range;
	real melee_chance;
	real melee_attack_range;
	real melee_abort_range;
	real melee_attack_timer;
	real melee_attack_delay_timer;
	real melee_leap_range_lower_bound;
	real melee_leap_range_upper_bound;
	real melee_leap_chance;
	real melee_leap_ideal_velocity;
	real melee_leap_max_velocity;
	real melee_leap_ballistic;
	real melee_leap_delay_timer;
	tag_reference berserk_weapon;
};

struct character_evasion_properties
{
	real evasion_danger_threshold_attacking;
	real evasion_delay_timer;
	real evasion_chance;
	real evasion_proximity_threshold;
	real dive_retreat_chance;
};

struct character_cover_properties
{
	unsigned long flags;
	real hide_time_lower_bound;
	real hide_time_upper_bound;
	real cover_vitality_threshold;
	real shield_fraction_hide;
	real cover_check_delay;
	real shield_fraction_emerge_attack;
	real cover_danger_threshold;
	real cover_danger_upper_threshold;
	real cover_chance_lower_bound;
	real cover_chance_upper_bound;
	real proximity_self_preserve;
	real disallow_cover_distance_from_visible_enemy;
	real proximity_melee_distance;
	real unreachable_enemy_cover_danger;
	real scary_target_threshold;
};

struct character_retreat_properties
{
	unsigned long flags;
	real shield_threshold;
	real scary_target_threshold;
	real danger_threshold;
	real proximity_threshold;
	real min_forced_cower_time;
	real max_forced_cower_time;
	real min_timeout_cower_time;
	real max_timeout_cower_time;
	real proximity_ambush_threshold;
	real awareness_ambush_threshold;
	real leader_dead_retreat_chance;
	real peer_dead_retreat_chance;
	real two_peers_dead_retreat_chance;
	real zig_zag_angle;
	real zig_zag_period;
	real retreat_throw_grenade_chance;
	tag_reference backup_weapon_reference;
};

struct character_search_properties
{
	unsigned long flags;
	real search_time_lower_bound;
	real search_time_upper_bound;
	real uncover_distance_min;
	real uncover_distance_max;
};

struct character_presearch_properties
{
	unsigned long flags;
	real min_presearch_time_min;
	real min_presearch_time_max;
	real max_presearch_time_min;
	real max_presearch_time_max;
	real min_certainty_radius;
	real deprecated_max_uncover_distance;
	real suppressing_fire_time_min;
	real suppressing_fire_time_max;
};

struct character_idle_properties
{
	unsigned long flags;
	real min_pose_delay_time;
	real max_pose_delay_time;
};

struct character_vocalization_properties
{
	real look_comment_time;
	real look_long_comment_time;
};

struct character_boarding_properties
{
	unsigned long flags;
	real max_distance;
	real abort_distance;
	real max_speed;
};

struct character_boss_properties
{
	byte pad0[0x4];
	real flurry_damage_threshold;
	real flurry_time;
};

struct character_accuracy_parameters
{
	real starting_accuracy;
	real ending_accuracy;
	real accuracy_time;
};

struct character_weapon_properties
{
	unsigned long flags;
	tag_reference weapon;
	real maximum_firing_range;
	real minimum_firing_range;
	real normal_combat_range_lower_bound;
	real normal_combat_range_upper_bound;
	real weapon_bombardment_range;
	real max_special_target_distance;
	real timid_combat_range_lower_bound;
	real timid_combat_range_upper_bound;
	real aggressive_combat_range_lower_bound;
	real aggressive_combat_range_upper_bound;
	real weapon_super_ballistic_range;
	real min_ballistic_range;
	real max_ballistic_range;
	real min_ballistic_fraction;
	real max_ballistic_fraction;
	real first_burst_delay_lower_bound;
	real first_burst_delay_upper_bound;
	real surprise_delay_time;
	real surprise_wildfire_time;
	real death_wildfire_chance;
	real death_wildfire_time;
	real_vector3d gun_offset_stand;
	real_vector3d gun_offset_crouch;
	short special_fire_mode;
	short special_fire_situation;
	real special_fire_chance;
	real special_fire_delay;
	real special_damage_modifier;
	real special_projectile_error;
	real weapon_loaded_lower_bound;
	real weapon_loaded_upper_bound;
	short weapon_ammo_lower_bound;
	short weapon_ammo_upper_bound;
	character_accuracy_parameters normal_accuracy;
	character_accuracy_parameters heroic_accuracy;
	character_accuracy_parameters legendary_accuracy;
	tag_block firing_patterns_v2;
	tag_reference melee_damage;
};

struct character_firing_pattern
{
	real rate_of_fire;
	real target_track_fraction;
	real target_lead_fraction;
	real burst_origin_radius;
	real burst_origin_angle;
	real burst_return_length_lower_bound;
	real burst_return_length_upper_bound;
	real burst_return_angle;
	real burst_duration_lower_bound;
	real burst_duration_upper_bound;
	real burst_separation_lower_bound;
	real burst_separation_upper_bound;
	real weapon_damage_modifier;
	real projectile_error_angle;
	real burst_maximum_angular_velocity;
	real burst_maximum_error_angle;
};

struct character_firing_pattern_properties
{
	tag_reference weapon;
	tag_block firing_patterns;
};

struct character_grenade_properties
{
	unsigned long flags;
	short grenade_type;
	short trajectory_type;
	short pad00;
	short minimum_enemy_count;
	real enemy_radius;
	real grenade_ideal_velocity;
	real grenade_maximum_velocity;
	real grenade_range_lower_bound;
	real grenade_range_upper_bound;
	real collateral_damage_radius;
	real throw_grenade_chance;
	real throw_grenade_delay;
	real grenade_uncover_chance;
	real anti_vehicle_grenade_chance;
	short grenades_lower_bound;
	short grenades_upper_bound;
	real dont_drop_grenades_chance;
};

struct character_vehicle_properties
{
	tag_reference unit;
	tag_reference style;
	unsigned long flags;
	real ai_pathfinding_radius;
	real ai_destination_radius;
	real ai_decel_distance;
	real ai_turning_radius;
	real ai_inner_turning_radius;
	real ai_ideal_turning_radius;
	real ai_steering_max_angle;
	real ai_max_steering_trigger_angle;
	real ai_max_angle_delta;
	real ai_oversteer_scale;
	real ai_oversteer_angle_lower_bound;
	real ai_oversteer_angle_upper_bound;
	real ai_sideslip_distance;
	real ai_avoidance_distance;
	real min_urgency;
	real ai_max_throttle;
	real ai_min_throttle_scale_goal;
	real ai_min_throttle_scale_turn;
	real ai_min_throttle_scale_direction;
	real ai_acceleration_scale;
	real throttle_blending;
	real theoretical_max_speed;
	real throttle_error_scale;
	real ai_aim_deviation_yaw;
	real ai_charge_tight_angle_distance;
	real ai_charge_tight_angle;
	real ai_charge_repeat_time;
	real ai_charge_look_ahead_time;
	real charge_distance;
	real charge_abort_distance;
	real ram_timeout;
	real ram_paralysis_time;
	real ai_cover_damage_threshold;
	real ai_cover_min_distance;
	real ai_cover_time;
	real ai_cover_min_boost_distance;
	real turtling_recent_damage_threshold;
	real turtling_min_time;
	real turtling_timeout;
	short object_ignore_size;
	short pad10;
};

struct character_definition
{
	unsigned long flags;
	tag_reference parent_reference;
	tag_reference unit_reference;
	tag_reference creature_reference;
	tag_reference style_reference;
	tag_reference major_character_reference;
	tag_block variants;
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
	tag_block boarding;
	tag_block boss;
	tag_block weapon;
	tag_block firing_pattern;
	tag_block grenades;
	tag_block vehicles;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
bool character_definition_resolve_references(long tag_index);
#endif
character_vitality_properties *character_definition_vitality_properties_get(long character_definition_index);
character_weapon_properties *actor_weapon_properties_get(long actor_index);
character_weapon_properties *character_weapon_properties_get(long actor_index, long weapon_definition_index);
character_firing_pattern_properties *actor_firing_pattern_properties_get(long actor_index);
character_firing_pattern_properties *character_firing_pattern_properties_get(long actor_index, long weapon_definition_index);
character_grenade_properties *actor_grenade_properties_get(long actor_index);
character_general_properties *character_definition_general_properties_get(long character_definition_index);
character_movement_properties *character_definition_movement_properties_get(long character_definition_index);
character_look_properties *character_definition_look_properties_get(long character_definition_index);
character_vehicle_properties *character_vehicle_properties_get(long actor_index, long unit_definition_index);
character_idle_properties *character_definition_idle_multi_properties_get(long actor_index);
character_retreat_properties *character_definition_retreat_multi_properties_get(long actor_index);
character_perception_properties *actor_perception_properties_get(long actor_index);
character_charge_properties *character_definition_charge_multi_properties_get(long actor_index);
character_vocalization_properties *character_definition_vocalization_properties_get(long character_definition_index);
character_boss_properties *character_definition_boss_properties_get(long character_definition_index);
character_grenade_properties *character_grenade_properties_get(long character_definition_index, short type);
character_cover_properties *character_definition_cover_multi_properties_get(long actor_index);
character_engage_properties *character_definition_engage_multi_properties_get(long actor_index);
character_evasion_properties *character_definition_evasion_multi_properties_get(long actor_index);
character_presearch_properties *character_definition_presearch_multi_properties_get(long actor_index);
character_search_properties *character_definition_search_multi_properties_get(long actor_index);
character_ready_properties *character_definition_ready_multi_properties_get(long actor_index);
character_boarding_properties *character_definition_boarding_properties_get(long character_definition_index);
character_placement_properties *character_definition_placement_properties_get(long character_definition_index);
character_swarm_properties *character_definition_swarm_multi_properties_get(long actor_index);

#endif // __CHARACTER_DEFINITIONS_H__
