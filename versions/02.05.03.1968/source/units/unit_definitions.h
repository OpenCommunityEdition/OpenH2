#ifndef __UNIT_DEFINITIONS_H__
#define __UNIT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "objects/object_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_unit_has_circular_aiming_angles_bit = 0,
	_unit_is_destroyed_after_dying_bit,
	_unit_has_slow_animation_interpolation_bit,
	_unit_fires_from_camera_bit,
	_unit_has_entrance_points_inside_bounding_sphere_bit,
	_unit_unused_bit,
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
	_unit_shield_sapping_bit,
	_unit_runs_around_flaming_bit,
	_unit_is_inconsequential_bit,
	_unit_is_special_bit,
	_unit_ignored_by_autoaiming_bit,
	_unit_shields_fry_infection_forms_bit,
	_unit_integrated_light_controls_weapon_directly_bit,
	_unit_integrated_light_fucking_lasts_forever_bit,
	NUMBER_OF_UNIT_DEFINITION_FLAGS
};

enum
{
	_unit_seat_is_invisible_bit = 0,
	_unit_seat_is_locked_bit,
	_unit_seat_is_driver_bit,
	_unit_seat_is_gunner_bit,
	_unit_seat_has_third_person_camera_bit,
	_unit_seat_allows_weapons_bit,
	_unit_seat_third_person_on_enter_bit,
	_unit_seat_slave_first_person_camera_bit,
	_unit_seat_allow_vehicle_communication_animations_bit,
	_unit_seat_not_valid_without_driver_bit,
	_unit_seat_allow_noncombatants_bit,
	_unit_seat_boarding_bit,
	NUMBER_OF_UNIT_SEAT_FLAGS
};

/* unit_seat.ai_seat_type */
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

/* unit.function_modes */
enum
{
	_unit_function_none = 0,
	_unit_function_driver_seat_power,
	_unit_function_gunner_seat_power,
	_unit_function_aiming_change,
	_unit_function_mouth_aperture,
	_unit_function_integrated_light_power,
	_unit_function_can_blink,
	_unit_function_shield_sapping,
	_unit_function_driven,
	_unit_function_gunned,
	NUMBER_OF_UNIT_FUNCTION_MODES
};

enum
{
	_powered_seat_driver = 0,
	_powered_seat_gunner,
	NUMBER_OF_POWERED_SEATS
};

enum
{
	_unit_camera_track_loose = 0,
	_unit_camera_track_tight,
	MAXIMUM_NUMBER_OF_UNIT_CAMERA_TRACKS
};

enum
{
	_unit_hud_default = 0,
	_unit_hud_multiplayer,
	NUMBER_OF_UNIT_HUD_TYPES
};

enum
{
	MAXIMUM_SEATS_PER_UNIT_DEFINITION = 32,
	MAXIMUM_INITIAL_WEAPONS_PER_UNIT = 4,
	MAXIMUM_IK_MARKERS_PER_SEAT = 4,
	MAXIMUM_DIALOGUE_VARIANTS_PER_UNIT = 16,
	MAXIMUM_HUDS_PER_SEAT = 16
};

/* ---------- types */

struct unit_camera
{
	c_old_string_id marker_name;
	c_old_string_id submerged_marker_name;
	real pitch_autolevel;
	real pitch_minimum;
	real pitch_maximum;
	tag_block unit_camera_tracks;                 /* unit_camera_track */
};

struct unit_camera_track
{
	tag_reference track;
	long unused[3];
};

struct unit_hud_reference
{
	tag_reference hud;
	long unused[8];
};

struct unit_seat
{
	unsigned long flags;
	c_old_string_id label;
	c_old_string_id marker_name;
	long unused[8];
	real_vector3d acceleration_scale;
	real scariness;
	short ai_seat_type;
	short boarding_seat;
	long unused2;
	real yaw_rate;
	real pitch_rate;
	unit_camera camera;
	tag_block seat_huds;                          /* unit_hud_reference */
	long pad0;
	short icon_text_index;
	short pad;
	real yaw_minimum;
	real yaw_maximum;
	tag_reference built_in_actor_reference;
	long unused3[5];
};

struct powered_seat_definition
{
	long pad;
	real powerup_time;
	real powerdown_time;
	long unused[14];
};

struct unit_initial_weapon
{
	tag_reference reference;
	long unused[5];
};

struct dialogue_variant_definition
{
	short variant_number;
	word pad;
	long unused;
	tag_reference dialogue_variant;
};

/* What follows the object in the definitions of bipeds and vehicles. */
struct _unit_definition
{
	unsigned long flags;
	short default_team;
	short constant_sound;
	real child_damage_fraction;
	tag_reference integrated_light_toggle_effect;
	short function_modes[4];
	real camera_field_of_view;
	real camera_impulse_stiffness;
	unit_camera camera;
	real_vector3d acceleration_scale;
	real integrated_light_poweron_time;
	real integrated_light_poweroff_time;
	real integrated_light_lifespan;
	real soft_ping_threshold;
	real soft_ping_minimum_interrupt_time;
	real hard_ping_threshold;
	real hard_ping_minimum_interrupt_time;
	real hard_death_threshold;
	real feign_death_threshold;
	real feign_death_time;
	real evade_distance;
	real dive_distance;
	long movement_unused;
	real stunned_movement_threshold;
	real feign_death_chance;
	real feign_death_repeat_chance;
	tag_reference spawned_actor_variant;
	short spawn_actor_lower_bound;
	short spawn_actor_upper_bound;
	real spawn_throw_velocity;
	real aiming_velocity_maximum;
	real aiming_acceleration_maximum;
	real casual_aiming_modifier;
	real looking_velocity_maximum;
	real looking_acceleration_maximum;
	long unused4[2];
	real ai_vehicle_avoidance_radius;
	real ai_danger_radius;
	tag_reference melee_damage;
	short blip_type;
	short pad;
	long unused[3];
	tag_block huds;                               /* unit_hud_reference */
	tag_block dialogue_variants;                  /* dialogue_variant_definition */
	real grenade_velocity;
	short grenade_type;
	short grenade_count;
	short runtime_soft_ping_minimum_interrupt_ticks;
	short runtime_hard_ping_minimum_interrupt_ticks;
	tag_block powered_seats;                      /* powered_seat_definition */
	tag_block initial_weapons;                    /* unit_initial_weapon */
	tag_block seats;                              /* unit_seat */
};

struct unit_definition
{
	_object_definition object;
	_unit_definition unit;
};

/* ---------- macros */

#define unit_definition_get(index) ((struct unit_definition *)tag_get('unit', index))

/* ---------- prototypes */

long unit_definition_get_active_hud_index(unit_definition const *unit_definition, bool in_multiplayer);
long unit_definition_get_seat_active_hud_index(unit_definition const *unit_definition, short seat_index, bool in_multiplayer);

#ifdef TAG_BUILD

/* ---------- globals */

extern enum_definition global_ai_seat_type_enum;

#endif // TAG_BUILD

#endif // __UNIT_DEFINITIONS_H__
