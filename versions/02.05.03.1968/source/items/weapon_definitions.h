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

#define WEAPON_DEFINITION_TAG 'weap'

enum
{
	k_max_melee_combo_hits = 3
};

enum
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
	NUMBER_OF_WEAPON_DEFINITION_FLAGS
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
	_weapon_function_none = 0,
	_weapon_function_heat,
	_weapon_function_primary_ammunition,
	_weapon_function_secondary_ammunition,
	_weapon_function_primary_rate_of_fire,
	_weapon_function_secondary_rate_of_fire,
	_weapon_function_ready,
	_weapon_function_primary_ejection_port,
	_weapon_function_secondary_ejection_port,
	_weapon_function_overheated,
	_weapon_function_primary_charged,
	_weapon_function_secondary_charged,
	_weapon_function_illumination,
	_weapon_function_age,
	_weapon_function_integrated_light,
	_weapon_function_primary_firing,
	_weapon_function_secondary_firing,
	_weapon_function_primary_can_fire,
	_weapon_function_secondary_can_fire,
	NUMBER_OF_WEAPON_FUNCTION_MODES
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
	NUMBER_OF_WEAPON_TYPES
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
	_weapon_trigger_primary = 0,
	_weapon_trigger_secondary,
	MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON
};

enum
{
	_weapon_trigger_tracks_projectile_bit = 0,
	_weapon_trigger_random_firing_effects_bit,
	_weapon_trigger_can_fire_with_partial_ammunition_bit,
	_weapon_trigger_latched_bit,
	_weapon_trigger_toggles_bit,
	_weapon_trigger_uses_weapon_origin_bit,
	_weapon_trigger_sticks_when_dropped_bit,
	_weapon_trigger_ejection_port_during_chamber_animation_bit,
	_weapon_trigger_discharging_spews_bit,
	_weapon_trigger_analog_rate_of_fire_bit,
	_weapon_trigger_use_error_when_unzoomed_bit,
	_weapon_trigger_projectiles_cannot_be_aimed_bit,
	_weapon_trigger_projectiles_have_identical_error_bit,
	NUMBER_OF_WEAPON_TRIGGER_FLAGS
};

enum
{
	_trigger_overcharged_none = 0,
	_trigger_overcharged_explodes,
	_trigger_overcharged_fire,
	NUMBER_OF_TRIGGER_OVERCHARGED_ACTIONS
};

enum
{
	_trigger_distribution_point = 0,
	_trigger_distribution_horizontal_fan,
	NUMBER_OF_TRIGGER_DISTRIBUTION_FUNCTIONS
};

enum
{
	_trigger_firing_effect = 0,
	_trigger_overheated_effect,
	_trigger_empty_effect,
	NUMBER_OF_TRIGGER_FIRING_EFFECTS
};

/* ---------- macros */

#define weapon_definition_get(index) ((struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, index))

/* ---------- types */

struct weapon_first_person_interface_definition
{
	tag_reference model;
	tag_reference animations;
};

struct weapon_interface_definition
{
	weapon_first_person_interface_definition first_person;
	long unused;
	tag_reference hud_interface;
};

struct weapon_magazine_interface_definition
{
	long unused[2];
	rectangle2d unused_rectangles[2];
};

struct s_melee_aim_assist_parameters
{
	real magnetism_angle;
	real magnetism_distance;
	real unused1[2];
	real throttle_magnitude;
	real throttle_minimum_distance;
	real throttle_maximum_adjustment_angle;
	real unused2;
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
};

struct weapon_ammunition_object
{
	short rounds;
	word unused[5];
	tag_reference object;
};

struct trigger_firing_effect
{
	short shots_lower_bound;
	short shots_upper_bound;
	long unused[8];
	tag_reference effects[NUMBER_OF_TRIGGER_FIRING_EFFECTS];
	tag_reference damage_effects[NUMBER_OF_TRIGGER_FIRING_EFFECTS];
};

struct weapon_magazine_definition
{
	unsigned long flags;
	short rounds_recharged_per_second;
	short rounds_total_initial;
	short rounds_total_maximum;
	short rounds_loaded_maximum;
	short rounds_unused[4];
	real reload_time;
	short rounds_reloaded;
	word pad;
	real chamber_time;
	weapon_magazine_interface_definition interface_definition;
	tag_reference reloading_effect;
	tag_reference chambering_effect;
	long unused[3];
	tag_block ammunition_objects;  /* weapon_ammunition_object */
};

struct weapon_trigger_definition
{
	unsigned long flags;
	real initial_rate_of_fire;
	real final_rate_of_fire;
	real rate_of_fire_acceleration_time;
	real rate_of_fire_deceleration_time;
	real blurred_rate_of_fire;
	real rate_of_fire_unused[2];
	short magazine_index;
	short rounds_per_shot;
	short minimum_rounds_loaded_per_shot;
	short rounds_between_tracers;
	short ammunition_unused[3];
	short firing_noise;
	real initial_error;
	real final_error;
	real error_acceleration_time;
	real error_deceleration_time;
	real error_unused[2];
	real charging_time;
	real charged_time;
	short overcharged_action;
	word pad;
	real charged_illumination;
	real spew_time;
	tag_reference charging_effect;
	short projectile_distribution_function;
	short projectiles_per_shot;
	real projectile_distribution_angle;
	real projectile_unused0[1];
	real projectile_error_inner_cone_angle;
	real projectile_error_angle_lower_bound;
	real projectile_error_angle_upper_bound;
	real_point3d first_person_weapon_offset;
	real projectile_unused1[1];
	tag_reference projectile;
	real ejection_port_recovery_time;
	real illumination_recovery_time;
	real ejection_port_unused[3];
	real heat_generated_per_round;
	real age_generated_per_round;
	real heat_unused[1];
	real overloading_time;
	long overloading_unused[2];
	real initial_angle_change_per_shot;
	real final_angle_change_per_shot;
	real angle_change_acceleration_rate;
	real angle_change_deceleration_rate;
	short angle_change_function;
	word pad1;
	real runtime_angle_change_acceleration_rate;
	real runtime_angle_change_deceleration_rate;
	long unused;
	real runtime_illumination_recovery_time;
	real runtime_ejection_port_recovery_time;
	real runtime_rate_of_fire_acceleration_time;
	real runtime_rate_of_fire_deceleration_time;
	real runtime_error_acceleration_time;
	real runtime_error_deceleration_time;
	tag_block firing_effects;  /* trigger_firing_effect */
};

struct _weapon_definition
{
	unsigned long flags;
	c_old_string_id label;
	short secondary_trigger_mode;
	short maximum_alternate_shots_loaded;
	short function_modes[4];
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
	s_melee_aim_assist_parameters melee_aim_assist_parameters;
	s_melee_damage_parameters melee_damage_parameters;
	long melee_unused[2];
	tag_reference actor_firing_parameters;
	real near_reticle_range;
	real far_reticle_range;
	real intersection_reticle_range;
	word pad;
	short zoom_level_count;
	real zoom_magnification_minimum;
	real zoom_magnification_maximum;
	::aim_assist_parameters aim_assist_parameters;
	short movement_penalty_mode;
	word pad1;
	real forward_movement_penalty;
	real sideways_movement_penalty;
	real properties_unused;
	real ai_minimum_target_range;
	real ai_idle_look_time_modifier;
	real scariness;
	real integrated_light_poweron_time;
	real integrated_light_poweroff_time;
	tag_reference integrated_light_on_effect;
	tag_reference integrated_light_off_effect;
	real age_heat_recovery_penalty;
	real age_rate_of_fire_penalty;
	real age_misfire_start;
	real age_misfire_chance;
	real age_unused[3];
	weapon_interface_definition interface_definition;
	tag_reference pickup_sound;
	tag_reference zoom_in_sound;
	tag_reference zoom_out_sound;
	tag_block unused_block;
	real active_camo_ding;
	real active_camo_regrowth_rate;
	long unused4[3];
	short unused5;
	short weapon_type;
	tag_block predicted_resources;
	tag_block magazines;  /* weapon_magazine_definition */
	tag_block triggers;  /* weapon_trigger_definition */
};

struct weapon_definition
{
	_object_definition object;
	_item_definition item;
	_weapon_definition weapon;
};

#endif // __WEAPON_DEFINITIONS_H__
