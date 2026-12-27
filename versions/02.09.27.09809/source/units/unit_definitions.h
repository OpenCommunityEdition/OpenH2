#ifndef __UNIT_DEFINITIONS_H__
#define __UNIT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "memory/static_arrays.h"
#include "objects/object_definitions.h"

/* ---------- constants */

enum e_unit_seat_flags
{
	_unit_seat_invisible_bit = 0,
	_unit_seat_locked_bit,
	_unit_seat_driver_bit,
	_unit_seat_gunner_bit,
	_unit_seat_third_person_camera_bit,
	_unit_seat_allows_weapons_bit,
	_unit_seat_third_person_on_enter_bit,
	_unit_seat_slave_first_person_camera_bit,
	_unit_seat_allow_vehicle_communication_animations_bit,
	_unit_seat_not_valid_without_driver_bit,
	_unit_seat_allow_noncombatants_bit,
	_unit_seat_boarding_bit,
	_unit_seat_ai_firing_disabled_at_full_acceleration_bit,
	_unit_seat_boarding_enter_seat_bit,
	_unit_seat_boarding_must_have_passenger_bit,
	_unit_seat_occupant_causes_open_close_bit,
	_unit_seat_not_for_player_bit,
	_unit_seat_not_for_non_player_bit,
	_unit_seat_player_only_gunner_bit,
	_unit_seat_invisible_under_major_damage_bit = 19,
	NUMBER_OF_UNIT_SEAT_FLAGS
};

enum
{
	_unit_ai_seat_none = 0,
	_unit_ai_seat_passenger,
	_unit_ai_seat_gunner,
	_unit_ai_seat_small_cargo,
	_unit_ai_seat_large_cargo,
	_unit_ai_seat_driver,
	k_unit_ai_seat_type_count
};

enum
{
	_unit_hud_default = 0,
	_unit_hud_multiplayer,
	NUMBER_OF_UNIT_HUD_TYPES
};

enum e_unit_definition_flags
{
	_unit_has_circular_aiming_angles_bit = 0,
	_unit_is_destroyed_after_dying_bit,
	_unit_has_slow_animation_interpolation_bit,
	_unit_fires_from_camera_bit,
	_unit_has_entrance_points_inside_bounding_sphere_bit,
	_unit_does_not_show_readied_weapon_bit,
	_unit_causes_passenger_dialogue_bit,
	_unit_resists_pings_bit,
	_unit_melee_attack_is_fatal_bit,
	_unit_does_not_reorient_during_pings_bit,
	_unit_has_no_aiming_bit,
	_unit_simple_creature_bit,
	_unit_impact_melee_attaches_bit,
	_unit_impact_melee_die_on_shield_bit,
	_unit_cannot_open_doors_automatically_bit,
	_unit_melee_attackers_cannot_attach_bit,
	_unit_never_unsuspecting_bit,
	_unit_doesnt_transfer_flashlight_function_bit,
	_unit_runs_around_flaming_bit,
	_unit_is_inconsequential_target_bit,
	_unit_is_special_bit,
	_unit_ignored_by_autoaiming_bit,
	_unit_shields_fry_infection_forms_bit,
	_unit_unused2_bit,
	_unit_unused3_bit,
	_unit_turret_controls_parent_gunner_bit,
	_unit_turret_receives_parent_gunner_bit,
	_unit_turret_is_primary_gun_bit,
	_unit_has_boost_bit,
	k_unit_definition_flags_count
};

enum
{
#ifdef TAG_BUILD
	MAXIMUM_NUMBER_OF_UNIT_CAMERA_TRACKS = 2,
	MAXIMUM_POSTURES_PER_UNIT = 20,
#endif
	MAXIMUM_SEATS_PER_UNIT_DEFINITION = 32,
#ifdef TAG_BUILD
	MAXIMUM_INITIAL_WEAPONS_PER_UNIT = 4,
	MAXIMUM_DIALOGUE_VARIANTS_PER_UNIT = 16
#endif
};

/* ---------- types */

struct s_unit_camera_track
{
	tag_reference track;
};

struct s_unit_camera
{
	string_id marker_name;
	string_id submerged_marker_name;
	real pitch_autolevel;
	real pitch_minimum;
	real pitch_maximum;
	tag_block unit_camera_tracks;                 /* s_unit_camera_track */
};

struct unit_seat_acceleration
{
#ifdef TAG_BUILD
	void postprocess();
#endif

	real_vector3d scale;
	real action_limit;
	real attachment_limit;
};

struct unit_seat
{
	c_flags_no_init<e_unit_seat_flags, unsigned long, NUMBER_OF_UNIT_SEAT_FLAGS> flags;
	string_id label;
	string_id marker_name;
	string_id entry_marker;
	string_id boarding_grenade_marker;
	string_id boarding_grenade_string_id;
	string_id boarding_melee_string_id;
	real ping_scale;
	real turnover_time;
	unit_seat_acceleration acceleration;
	real scariness;
	short ai_seat_type;
	short boarding_seat;
	real listener_interpolation_fraction;
	real yaw_rate_min_speed;
	real yaw_rate_max_speed;
	real pitch_rate_min_speed;
	real pitch_rate_max_speed;
	real min_speed_reference;
	real max_speed_reference;
	real speed_exponent;
	s_unit_camera camera;
	tag_block new_hud_interfaces;                 /* unit_hud_reference */
	string_id enter_seat_string_id;
	real yaw_minimum;
	real yaw_maximum;
	tag_reference built_in_actor_reference;
	real entry_radius;
	real entry_marker_cone_angle;
	real entry_marker_facing_angle;
	real entry_maximum_relative_velocity;
	string_id invisible_seat_region;
	long invisible_seat_runtime_region_index;
};

struct s_unit_lipsync_scales
{
	real attack_weight;
	real decay_weight;
};

#ifdef TAG_BUILD
struct s_unit_additional_node_names
{
	string_id preferred_gun_node;
};

struct s_posture_definition
{
	string_id name;
	real_vector3d pill_offset;
};
#endif

struct unit_hud_reference
{
	tag_reference hud;
};

struct powered_seat_definition
{
	real powerup_time;
	real powerdown_time;
};

struct dialogue_variant_definition
{
	short variant_number;
	word pad;
	tag_reference dialogue_variant;
};

/* What follows the object in the definitions of bipeds and vehicles. */
struct _unit_definition
{
	c_flags_no_init<e_unit_definition_flags, unsigned long, k_unit_definition_flags_count> flags;
	short default_team;
	short constant_sound;
	tag_reference integrated_light_toggle_effect;
	real camera_field_of_view;
	real camera_impulse_stiffness;
	s_unit_camera camera;
	unit_seat_acceleration acceleration;
	real soft_ping_threshold;
	real soft_ping_minimum_interrupt_time;
	real hard_ping_threshold;
	real hard_ping_minimum_interrupt_time;
	real hard_death_threshold;
	real feign_death_threshold;
	real feign_death_time;
	real evade_distance;
	real dive_distance;
	real stunned_movement_threshold;
	real feign_death_chance;
	real feign_death_repeat_chance;
	tag_reference automatic_spawn_character;
	short spawn_actor_lower_bound;
	short spawn_actor_upper_bound;
	real spawn_throw_velocity;
	real aiming_velocity_maximum;
	real aiming_acceleration_maximum;
	real casual_aiming_modifier;
	real looking_velocity_maximum;
	real looking_acceleration_maximum;
	string_id right_hand_node;
	string_id left_hand_node;
	string_id preferred_gun_node;
	tag_reference melee_damage;
	tag_reference boarding_melee_damage;
	tag_reference boarding_melee_response;
	tag_reference landing_melee_damage;
	tag_reference flurry_melee_damage;
	tag_reference obstacle_smash_damage;
	short blip_type;
	short item_owner_size;
	tag_block postures;                           /* s_posture_definition */
	tag_block new_hud_interfaces;                 /* unit_hud_reference */
	tag_block dialogue_variants;                  /* dialogue_variant_definition */
	real grenade_velocity;
	short grenade_type;
	short grenade_count;
	tag_block powered_seats;                      /* powered_seat_definition */
	tag_block initial_weapons;                    /* unit_initial_weapon */
	tag_block seats;                              /* unit_seat */
	real boost_peak_power;
	real boost_rise_time;
	real boost_peak_time;
	real boost_fall_time;
	real boost_dead_time;
	s_unit_lipsync_scales lipsync_scales;
};

struct unit_definition
{
	_object_definition object;
	_unit_definition unit;
};

struct unit_initial_weapon
{
	tag_reference reference;
};

/* ---------- macros */

#define unit_definition_get(index) ((struct unit_definition *)tag_get('unit', index))

/* ---------- forward declarations */

enum string_id;

/* ---------- prototypes */

long unit_definition_get_active_hud_index(unit_definition const *unit_definition, bool in_multiplayer);
long unit_definition_get_seat_active_hud_index(unit_definition const *unit_definition, short seat_index, bool in_multiplayer);
long unit_definition_get_active_new_hud_index(unit_definition const *unit_definition, bool in_multiplayer);
long unit_definition_get_seat_active_new_hud_index(unit_definition const *unit_definition, short seat_index, bool in_multiplayer);
unit_seat *unit_definition_find_seat(unit_definition *definition, string_id seat_label);

/* ---------- globals */

#ifdef TAG_BUILD
extern enum_definition global_ai_seat_type_enum;
#endif

#endif // __UNIT_DEFINITIONS_H__
