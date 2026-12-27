#ifndef __CREATURES_H__
#define __CREATURES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_scenario_definitions.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* s_creature_control_data.control_flags */
enum
{
	_creature_control_action_initiate_bit = 0,
	_creature_control_action_initiate_looping_bit,
	_creature_control_action_override_bit,
	_creature_control_impact_bipeds_bit,
	_creature_control_action_jump_bit,
	k_creature_control_flags_count
};

enum
{
	_creature_turning_speed_alert = 0,
	_creature_turning_speed_casual,
	k_creature_turning_speeds_count
};

enum e_creature_flags
{
	_creature_actively_controlled_bit = 0,
	_creature_action_playing_bit,
	_creature_action_looping_bit,
	_creature_ignore_translation_bit,
	_creature_moving_bit,
	_creature_airborne_bit,
	_creature_effected_by_phantom_this_tick_bit,
	_creature_no_contact_with_ground_bit,
	_creature_slipping_bit,
	k_creature_flags_count
};

/* ---------- macros */

#define creature_get(index) ((creature_datum *)object_get_and_verify_type(index, _object_mask_creature))

/* ---------- forward declarations */

struct object_placement_data;
struct s_damage_aftermath_result_data;
struct s_damage_data;

/* ---------- types */

struct s_creature_control_data
{
	string_id animation_mode;
	string_id animation_state;
	unsigned short control_flags;
	char turning_speed;
	real_vector3d throttle;
	real_vector3d forward;
	real_vector3d up;
};

struct _creature_datum
{
	c_flags_no_init<e_creature_flags, unsigned short, k_creature_flags_count> flags;
	short team_index;
	byte airborne_ticks;
	byte ground_ticks;
	long ai_state_type;
	object_header_block_reference ai_state_storage;
	s_creature_control_data control_data;
	real_vector3d turning_velocity;
	real bank;
	c_character_physics_component physics;
	char attached_damage_timer;
	short destroy_after_death_timer;
};

struct creature_datum
{
	long definition_index;
	_object_datum object;
	_creature_datum creature;
};

struct s_scenario_creature
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
};

/* ---------- prototypes */

bool creature_new(long creature_index, object_placement_data *data, bool *out_of_memory);
bool creature_update(long creature_index);
bool creature_move_update_airborne(long creature_index);
bool creature_move_update_jumping(long creature_index);
void creature_move(long creature_index);
void creature_get_head_position(long creature_index, real_point3d *head_position);
void creature_get_center_of_mass(long creature_index, real_point3d *center_of_mass);
void creature_get_facing_vector(long creature_index, real_vector3d *facing_vector);
bool creature_is_busy(long creature_index);
void creature_control(long creature_index, s_creature_control_data const *data);
void creature_control_clear(s_creature_control_data *data);
void creature_control_verify(s_creature_control_data const *data);
void creature_set_actively_controlled(long creature_index, bool actively_controlled);
void creature_accelerate(long creature_index, real_vector3d const *acceleration);
void creature_effected_by_shape_phantom_this_tick(long creature_index);
void creature_damage_aftermath_compute(long creature_index, long being_damaged_flags, s_damage_data const *damage_data, s_damage_aftermath_result_data *result_data);
void creature_damage_aftermath_apply(long creature_index, s_damage_aftermath_result_data const *result_data);
void creature_render_debug(long creature_index);

#endif // __CREATURES_H__
