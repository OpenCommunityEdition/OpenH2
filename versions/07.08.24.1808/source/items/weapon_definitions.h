#ifndef __WEAPON_DEFINITIONS_H__
#define __WEAPON_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "game/aim_assist.h"
#include "items/item_definitions.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_weapon_zoom_levels = 4,
	k_max_melee_combo_hits = 3
};

enum
{
	_weapon_magazine_primary = 0,
	_weapon_magazine_secondary,
	MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON
};

enum
{
	_weapon_magazine_wastes_rounds_when_reloaded_bit = 0,
	_weapon_magazine_must_be_chambered_every_shot_bit,
	NUMBER_OF_WEAPON_MAGAZINE_FLAGS
};

enum
{
	_weapon_barrel_primary = 0,
	_weapon_barrel_secondary,
	k_weapon_barrel_count
};

enum
{
	_weapon_barrel_effect_firing_effect = 0,
	_weapon_barrel_effect_overheated_effect,
	_weapon_barrel_effect_empty_effect,
	k_weapon_barrel_effect_count
};

enum
{
	_barrel_prediction_type_none = 0,
	_barrel_prediction_type_continuous,
	_barrel_prediction_type_instant,
	k_barrel_prediction_type_count
};

enum e_weapon_barrel_definition_flags
{
	_weapon_barrel_tracks_projectile_bit = 0,
	_weapon_barrel_random_firing_effects_bit,
	_weapon_barrel_can_fire_with_partial_ammunition_bit,
	_weapon_barrel_uses_weapon_origin_bit,
	_weapon_barrel_ejection_port_during_chamber_animation_bit,
	_weapon_barrel_use_error_when_unzoomed_bit,
	_weapon_barrel_projectiles_cannot_be_aimed_bit,
	_weapon_barrel_projectiles_have_identical_error_bit,
	_weapon_barrel_projectiles_fire_parallel_bit,
	_weapon_barrel_cannot_fire_while_others_firing_bit,
	_weapon_barrel_cannot_fire_while_others_recovering_bit,
	_weapon_barrel_dont_clear_fire_after_recovering_bit,
	_weapon_barrel_stagger_across_multiple_markers_bit,
	_weapon_barrel_fires_locked_projectiles_bit,
	k_weapon_barrel_flags_count
};

enum
{
	_weapon_barrel_distribution_point = 0,
	_weapon_barrel_distribution_horizontal_fan,
	k_weapon_barrel_distribution_count
};

enum
{
	_weapon_trigger_primary = 0,
	_weapon_trigger_secondary,
	k_weapon_trigger_count
};

enum
{
	_weapon_trigger_input_right_trigger = 0,
	_weapon_trigger_input_left_trigger,
	_weapon_trigger_input_melee_attack,
	k_weapon_trigger_input_count
};

enum
{
	_weapon_trigger_overcharged_action_none = 0,
	_weapon_trigger_overcharged_action_explodes,
	_weapon_trigger_overcharged_action_fire,
	k_weapon_trigger_overcharged_action_count
};

enum
{
	_weapon_trigger_behavior_spew = 0,
	_weapon_trigger_behavior_latch,
	_weapon_trigger_behavior_latch_autofire,
	_weapon_trigger_behavior_charge,
	_weapon_trigger_behavior_latch_zoom,
	_weapon_trigger_behavior_latch_rocket_launcher,
	k_weapon_trigger_behavior_count
};

enum
{
	_weapon_trigger_autofire_action_fire = 0,
	_weapon_trigger_autofire_action_charge,
	_weapon_trigger_autofire_action_track,
	_weapon_trigger_autofire_action_fire_other,
	k_weapon_trigger_autofire_action_count
};

enum
{
	_trigger_prediction_type_none = 0,
	_trigger_prediction_type_spew,
	_trigger_prediction_type_charge,
	k_trigger_prediction_type_count
};

enum
{
	_weapon_trigger_autofire_single_action_bit = 0,
	k_weapon_trigger_flags_count
};

enum e_weapon_definition_flags
{
	_weapon_vertical_heat_display_bit = 0,
	_weapon_mutually_exclusive_triggers_bit,
	_weapon_attacks_on_bump_bit,
	_weapon_must_be_readied_bit,
	_weapon_doesnt_count_toward_maximum_bit,
	_weapon_aim_assists_only_when_zoomed_bit,
	_weapon_prevents_grenade_throwing_bit,
	_weapon_must_be_picked_up_bit,
	_weapon_holds_triggers_when_dropped_bit,
	_weapon_prevents_melee_attack_bit,
	_weapon_detonates_when_dropped_bit,
	_weapon_cannot_fire_at_maximum_age_bit,
	_weapon_secondary_trigger_overrides_grenades_bit,
	_weapon_does_not_depower_active_camo_bit,
	_weapon_enables_unit_integrated_night_vision_bit,
	_weapon_non_players_use_melee_damage_bit,
	_weapon_forces_no_binoculars_bit,
	_weapon_loop_first_person_firing_animation_bit,
	_weapon_prevents_sprinting_bit,
	_weapon_cannot_fire_while_boosting_bit,
	_weapon_prevents_driving_bit,
	_weapon_prevents_gunning_bit,
	_weapon_can_be_dual_wielded_bit,
	_weapon_can_only_be_dual_wielded_bit,
	_weapon_melee_only_bit,
	_weapon_cannot_fire_if_parent_dead_bit,
	_weapon_ages_with_each_kill_bit,
	_weapon_uses_old_dual_weapon_error_bit,
	_weapon_melee_attacks_with_primary_trigger_bit,
	_weapon_cannot_be_used_by_player_bit,
	k_weapon_definition_flags_count
};

enum
{
	_weapon_secondary_trigger_normal = 0,
	_weapon_secondary_trigger_slaved_to_primary,
	_weapon_secondary_trigger_inhibits_primary,
	_weapon_secondary_trigger_loads_alternate_ammunition,
	_weapon_secondary_trigger_loads_multiple_primary_ammunition,
	NUMBER_OF_WEAPON_SECONDARY_TRIGGER_MODES
};

enum
{
	_weapon_movement_penalty_always = 0,
	_weapon_movement_penalty_when_zoomed,
	_weapon_movement_penalty_when_zoomed_or_reloading,
	NUMBER_OF_WEAPON_MOVEMENT_PENALTY_MODES
};

enum
{
	_weapon_type_undefined = 0,
	_weapon_type_shotgun,
	_weapon_type_needler,
	_weapon_type_plasma_pistol,
	_weapon_type_plasma_rifle,
	_weapon_type_rocket_launcher,
	_weapon_type_energy_blade,
	NUMBER_OF_WEAPON_TYPES
};

enum
{
	_weapon_tracking_type_none = 0,
	_weapon_tracking_type_human,
	_weapon_tracking_type_plasma,
	NUMBER_OF_WEAPON_TRACKING_TYPES
};

enum
{
	_weapon_multiplayer_type_none = 0,
	_weapon_multiplayer_type_ctf_flag,
	_weapon_multiplayer_type_oddball_ball,
	_weapon_multiplayer_type_headhunter_head,
	_weapon_multiplayer_type_juggernaut_powerup,
	NUMBER_OF_MULTIPLAYER_WEAPON_TYPES
};

/* ---------- types */

struct weapon_ammunition_object
{
	short rounds;
	short pad;
	tag_reference object;
};

struct weapon_magazine_interface_definition
{
	long unused[2];
	rectangle2d unused_rectangles[2];
};

struct weapon_magazine_definition
{
	unsigned long flags;
	short rounds_recharged_per_second;
	short rounds_total_initial;
	short rounds_total_maximum;
	short rounds_loaded_maximum;
	short rounds_inventory_maximum;
	short rounds_unused;
	real reload_time;
	short rounds_reloaded;
	short pad;
	real chamber_time;
	weapon_magazine_interface_definition interface_definition;
	tag_reference reloading_effect;
	tag_reference reloading_damage_effect;
	tag_reference chambering_effect;
	tag_reference chambering_damage_effect;
	tag_block ammunition_objects;                   /* weapon_ammunition_object */
};

struct barrel_firing_effect
{
	short shots_lower_bound;
	short shots_upper_bound;
	tag_reference effects[k_weapon_barrel_effect_count];
	tag_reference damage_effects[k_weapon_barrel_effect_count];
};

struct weapon_barrel_definition
{
	c_flags_no_init<e_weapon_barrel_definition_flags, unsigned long, k_weapon_barrel_flags_count> flags;
	real initial_rate_of_fire;
	real final_rate_of_fire;
	real rate_of_fire_acceleration_time;
	real rate_of_fire_deceleration_time;
	real barrel_spin_scale;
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

struct weapon_trigger_definition
{
	struct s_autofire_fields
	{
		real autofire_time;
		real autofire_throw;
		short secondary_action;
		short primary_action;
	};

	struct s_charging_fields
	{
		real charging_time;
		real charged_time;
		short overcharged_action;
		short pad;
		real charged_illumination;
		real spew_time;
		tag_reference charging_effect;
		tag_reference charging_damage_effect;
	};

	unsigned long flags;
	short input;
	short behavior;
	short primary_barrel_index;
	short secondary_barrel_index;
	short trigger_prediction_type;
	short unused;
	s_autofire_fields autofire;
	s_charging_fields charging;
};

struct melee_aim_assist_parameters
{
	real magnetism_angle;
	real magnetism_distance;
	real throttle_magnitude;
	real throttle_minimum_distance;
	real throttle_maximum_adjustment_angle;
};

struct s_melee_damage_effects
{
	tag_reference damage_effect;
	tag_reference response_effect;
};

struct s_melee_damage_parameters
{
	real_euler_angles2d damage_pyramid_angles;
	real damage_pyramid_depth;
	s_melee_damage_effects combo_damage_effects[k_max_melee_combo_hits];
	s_melee_damage_effects melee_lunge_damage_effects;
};

struct weapon_first_person_interface_definition
{
	tag_reference model;
	tag_reference animations;
};

struct weapon_interface_definition_new
{
	long unused[4];
	tag_block first_person;                         /* weapon_first_person_interface_definition, by e_player_character_type */
	tag_reference new_hud_interface;
};

struct _weapon_definition
{
	c_flags_no_init<e_weapon_definition_flags, unsigned long, k_weapon_definition_flags_count> flags;
	c_old_string_id old_label;
	short secondary_trigger_mode;
	short maximum_alternate_shots_loaded;
	real turn_on_time;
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
	tag_reference overheated_effect;
	tag_reference overheated_damage_effect;
	tag_reference detonation_effect;
	tag_reference detonation_damage_effect;
	tag_reference melee_attack_damage;
	tag_reference melee_attack_response;
	::melee_aim_assist_parameters melee_aim_assist_parameters;
	s_melee_damage_parameters melee_damage_parameters;
	byte melee_damage_reporting_type;
	byte damage_reporting_unused;
	short zoom_level_count;
	real zoom_magnification_minimum;
	real zoom_magnification_maximum;
	::aim_assist_parameters aim_assist_parameters;
	short movement_penalty_mode;
	short pad;
	real forward_movement_penalty;
	real sideways_movement_penalty;
	real scariness;
	real weapon_power_on_time;
	real weapon_power_off_time;
	tag_reference weapon_power_on_effect;
	tag_reference weapon_power_off_effect;
	real age_heat_recovery_penalty;
	real age_rate_of_fire_penalty;
	real age_misfire_start;
	real age_misfire_chance;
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
	tag_block triggers;                             /* weapon_trigger_definition */
	tag_block barrels;                              /* weapon_barrel_definition */
	real runtime_weapon_power_on_velocity;
	real runtime_weapon_power_off_velocity;
	real first_person_movement_max_acceleration;
	real first_person_movement_max_velocity;
	real first_person_turning_max_acceleration;
	real first_person_turning_max_velocity;
	tag_reference deployed_vehicle;
	tag_reference aged_effect;
	tag_reference aged_weapon;
	real_point3d first_person_weapon_offset;
	real_vector2d first_person_scope_size;
};

struct weapon_definition
{
	_object_definition object;
	_item_definition item;
	_weapon_definition weapon;
};

/* ---------- macros */

#define weapon_definition_get(index) ((struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, index))

/* ---------- prototypes/WEAPON_DEFINITIONS.CPP */

weapon_first_person_interface_definition const *weapon_definition_get_first_person_interface(weapon_definition const *definition, long player_character_type);

#ifdef TAG_BUILD
/* ---------- tag definitions */

extern tag_reference_definition global_weapon_reference;
#endif

#endif // __WEAPON_DEFINITIONS_H__
