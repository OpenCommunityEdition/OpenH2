#ifndef __DAMAGE_EFFECT_DEFINITIONS_H__
#define __DAMAGE_EFFECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* damage_definition.flags */
enum
{
	_damage_does_not_hurt_owner_bit = 0,
	_damage_can_cause_headshots_bit,
	_damage_pings_resistant_units_bit,
	_damage_does_not_hurt_friends_bit,
	_damage_does_not_ping_units_bit,
	_damage_detonates_explosives_bit,
	_damage_only_hurts_shields_bit,
	_damage_causes_flaming_death_bit,
	_damage_draw_indicators_down_bit,
	_damage_skips_shields_bit,
	_damage_does_not_hurt_infection_forms_bit,
	_damage_transfer_apply_minimum_always_bit,
	_damage_infection_form_pop_bit,
	_damage_ignores_seat_scales_for_direct_damage_bit,
	_damage_forces_hard_ping_if_body_damaged_bit,
	_damage_does_not_hurt_players_bit,
	NUMBER_OF_DAMAGE_DEFINITION_FLAGS
};

enum
{
	_screen_flash_type_none = 0,
	_screen_flash_type_lighten,
	_screen_flash_type_darken,
	_screen_flash_type_max,
	_screen_flash_type_min,
	_screen_flash_type_invert,
	_screen_flash_type_tint,
	NUMBER_OF_SCREEN_FLASH_TYPES
};

enum
{
	_screen_flash_low_priority = 0,
	_screen_flash_medium_priority,
	_screen_flash_high_priority,
	NUMBER_OF_SCREEN_FLASH_PRIORITIES
};

enum
{
	_rumble_frequency_low = 0,
	_rumble_frequency_high,
	NUMBER_OF_RUMBLE_FREQUENCIES
};

enum
{
	_damage_effect_player_response_type_shielded = 0,
	_damage_effect_player_response_type_unshielded,
	_damage_effect_player_response_type_all,
	k_number_of_damage_effect_player_response_types
};

enum
{
	_damage_side_effect_none = 0,
	_damage_side_effect_harmless,
	_damage_side_effect_lethal_to_the_unsuspecting,
	_damage_side_effect_emp,
	NUMBER_OF_DAMAGE_SIDE_EFFECTS
};

enum
{
	_damage_category_none = 0,
	_damage_category_falling,
	_damage_category_bullet,
	_damage_category_grenade,
	_damage_category_highexplosive,
	_damage_category_sniper,
	_damage_category_melee,
	_damage_category_flame,
	_damage_category_mountedweapon,
	_damage_category_vehicle,
	_damage_category_plasma,
	_damage_category_needle,
	_damage_category_shotgun,
	NUMBER_OF_DAMAGE_CATEGORIES
};

/* s_damage_effect_definition.flags */
enum
{
	_damage_effect_dont_scale_damage_by_distance_bit = 0,
	_damage_effect_area_damage_only_affects_players_bit,
	NUMBER_OF_DAMAGE_EFFECT_DEFINITION_FLAGS
};

/* ---------- macros */

#define damage_effect_definition_get(index) ((struct s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, index))

/* ---------- types */

enum string_id;

struct screen_flash_definition
{
	short type;
	short priority;
	real duration;
	short fade_function;
	word pad;
	real max_intensity;
	real_argb_color screen_flash_color;
};

struct s_rumble_frequency_definition
{
	real time_period_in_seconds;
	c_function_definition rumble_function;
};

struct s_rumble_definition
{
	s_rumble_frequency_definition rumble_frequencies[NUMBER_OF_RUMBLE_FREQUENCIES];
};

struct camera_impulse_definition
{
	real temporary_duration;
	short temporary_transition;
	word pad;
	real temporary_rotation;
	real temporary_translation;
	real temporary_jitter_lower_bound;
	real temporary_jitter_upper_bound;
};

struct camera_shake_definition
{
	real duration;
	short falloff_transition_function;
	word pad0;
	real random_translation_magnitude;
	real random_rotation_magnitude;
	short periodic_function;
	word pad1;
	real periodic_period;
	real periodic_weight;
};

struct damage_definition
{
	short side_effect;
	short category;
	unsigned long flags;
	real area_of_effect_core_radius;
	real damage_minimum;
	real damage_lower_bound;
	real damage_upper_bound;
	real area_of_effect_inner_cone_angle;
	real area_of_effect_outer_cone_angle;
	real active_camouflage_damage;
	real stun;
	real maximum_stun;
	real stun_time;
	real instantaneous_acceleration;
	real rider_direct_damage_scale;
	real rider_maximum_transfer_damage_scale;
	real rider_minimum_transfer_damage_scale;
	string_id general_damage;
	string_id specific_damage;
};

struct damage_breaking_effect_definition
{
	real forward_velocity;
	real forward_radius;
	real forward_exponent;
	real outward_velocity;
	real outward_radius;
	real outward_exponent;
};

struct s_damage_effect_sound_effect_definition
{
	string_id effect_id;
	real effect_time;
	c_function_definition scale_function;
};

struct s_damage_effect_player_response_definition
{
	word type;
	word pad;
	screen_flash_definition screen_flash;
	s_rumble_definition rumble;
	s_damage_effect_sound_effect_definition sound_effect;
};

struct s_damage_effect_definition
{
	real falloff_radius;
	real cutoff_radius;
	real cutoff_scale;
	unsigned long flags;
	damage_definition damage;
	real ai_stun_radius;
	real ai_stun_min;
	real ai_stun_max;
	real shake_radius;
	real emp_radius;
	tag_block player_responses;                   /* s_damage_effect_player_response_definition */
	camera_impulse_definition camera_impulse;
	camera_shake_definition camera_shake;
	tag_reference sound;
	damage_breaking_effect_definition breaking_effect;
};

#ifdef TAG_BUILD

/* ---------- globals */

extern tag_reference_definition global_damage_reference;

#endif

#endif // __DAMAGE_EFFECT_DEFINITIONS_H__
