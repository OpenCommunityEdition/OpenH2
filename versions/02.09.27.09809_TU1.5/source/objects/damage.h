#ifndef __DAMAGE_H__
#define __DAMAGE_H__
#pragma once

/* ---------- headers */

#include "game/materials.h"
#include "math/real_math.h"
#include "objects/damage_owner.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* s_damage_data.flags */
enum
{
	_damage_area_of_effect_bit = 0,
	_damage_create_localized_effect_bit,
	_damage_kill_instantly_bit,
	_damage_from_weapon_bit,
	_damage_silent_bit,
	_damage_bypasses_shields_bit,
	_damage_damaged_one_object_bit,
	_damage_no_statistics_bit,
	_damage_collision_bit,
	_damage_transferred_bit,
	_damage_last_driver_just_died_bit,
	_damage_bypass_cheats_bit,
	_damage_attached_damage_bit,
	_damage_outside_aoe_damage_range_bit,
	NUMBER_OF_DAMAGE_DATA_FLAGS
};

/* s_damage_response_data.being_damaged_flags */
enum
{
	_object_being_damaged_body_depleted_bit = 0,
	_object_being_damaged_region_destroyed_bit,
	_object_being_damaged_body_destroyed_bit,
	_object_being_damaged_shield_depleted_bit,
	_object_being_damaged_by_friendly_bit,
	_object_being_damaged_multiplied_by_difficulty_bit,
	_object_being_damaged_killed_instantly_bit,
	_object_being_damaged_headshot_bit,
	_object_being_damaged_force_hard_ping_bit,
	_object_being_damaged_primary_recipient_bit,
	_object_being_damaged_special_death_bit,
	NUMBER_OF_OBJECT_BEING_DAMAGED_FLAGS
};

/* s_damage_aftermath_result_data.flags */
enum
{
	_object_damage_aftermath_body_depleted_bit = 0,
	_object_damage_aftermath_shield_depleted_bit,
	_object_damage_aftermath_area_of_effect_bit,
	_object_damage_aftermath_any_damage_dealt_bit,
	_object_damage_aftermath_damaged_by_friendly_bit,
	_object_damage_aftermath_silent_bit,
	_object_damage_aftermath_killed_instantly_bit,
	_object_damage_aftermath_headshot_bit,
	_object_damage_aftermath_primary_recipient_bit,
	_object_damage_aftermath_outside_aoe_damage_range_bit,
	_object_damage_aftermath_object_destroyed_bit,
	_object_damage_aftermath_no_statistics_bit,
	NUMBER_OF_OBJECT_DAMAGE_AFTERMATH_FLAGS
};

enum e_damage_section_response_type
{
	_damage_section_response_fire = 0,
	_damage_section_response_effect_only,
	k_damage_section_response_type_count
};

enum
{
	_damage_part_gut = 0,
	_damage_part_chest,
	_damage_part_head,
	_damage_part_left_shoulder,
	_damage_part_left_arm,
	_damage_part_left_leg,
	_damage_part_left_foot,
	_damage_part_right_shoulder,
	_damage_part_right_arm,
	_damage_part_right_leg,
	_damage_part_right_foot,
	NUMBER_OF_DAMAGE_PARTS
};

/* ---------- types */

struct s_damage_data
{
	long definition_index;
	unsigned long flags;
	s_damage_owner damage_owner;
	long collision_damage_object_index;
	long damage_creating_object_index;
	location location;
	real_point3d origin;
	real_point3d epicenter;
	real_vector3d direction;
	real_vector3d aoe_force_direction;
	real scale;
	real shake_scale;
	real multiplier;
	real area_of_effect_distance;
	real area_of_effect_intensity;
	bool area_of_effect_emp;
	real_vector3d area_of_effect_forward;
	real material_effect_scale;
	c_global_material_type global_material_type;
	short shot_id;
	struct s_projectile_material_response_definition const *material_response;
	byte damage_reporting_info;
};

struct s_damage_aftermath_result_data
{
	byte damage_reporting_info;
	unsigned long flags;
	long damage_definition_index;
	s_damage_owner damage_owner;
	real_vector3d direction;
	real_point3d epicenter;
	real unknown30;
	real scale;
	real shake_scale;
	long body_part;
	short node_index;
	real body_damage;
	real shield_damage;
	real area_of_effect_distance;
	long ping_type;
};

/* ---------- forward declarations */

enum e_physics_model_constraint_type;
enum string_id;
class c_global_material_type;
union real_vector3d;
struct s_damage_owner;

/* ---------- prototypes */

void damage_initialize(void);
void damage_dispose(void);
void damage_initialize_for_new_map(void);
void damage_dispose_from_old_map(void);
void damage_render_debug(void);
real damage_armor_table_lookup(string_id default_damage_type, string_id specific_damage_type, string_id default_armor_type, string_id specific_armor_type);
void object_initialize_vitality(long object_index, real *custom_body_vitality, real *custom_shield_vitality);
real object_get_actual_body_vitality(long object_index, bool ignore_difficulty);
real object_get_actual_shield_vitality(long object_index, bool ignore_difficulty);
real object_get_maximum_body_vitality(long object_index, bool ignore_difficulty);
real object_get_maximum_shield_vitality(long object_index, bool ignore_difficulty);
bool object_damage_update(long object_index);
bool object_restore_body(long object_index);
void object_deplete_body(long object_index, s_damage_owner const *depleter, bool can_euthanize_parents, bool special_death);
void object_deplete_shield(long object_index);
bool object_double_charge_shield(long object_index);
void object_can_take_damage(long object_list_index);
void object_cannot_take_damage(long object_list_index);
void object_set_ranged_attack_inhibited(long object_index, bool inhibited);
void object_set_melee_attack_inhibited(long object_index, bool inhibited);
short object_model_targets_destroyed(long object_index, string_id model_target_name_id);
bool object_model_target_destroyed(long object_index, string_id model_target_name_id);
void object_damage_damage_section(long object_index, string_id damage_section_string_id, real damage);
c_global_material_type object_get_material(long object_index, long collision_material_index);
void object_apply_damage_aftermath(long object_index, s_damage_aftermath_result_data const *result_data);
void damage_control_get(char const *name);
void damage_control_set(char const *name, bool value);
void render_debug_object_damage(void);
bool object_constraint_is_broken(long object_index, e_physics_model_constraint_type constraint_type, long constraint_index);
bool object_constraint_is_loosened(long object_index, e_physics_model_constraint_type constraint_type, long constraint_index);
void object_damage_handle_resurrection(long object_index);
void damage_handle_vehicle_exit(long unit_index, long parent_unit_index);
void damage_section_response_fire_from_simulation_event(long object_index, long damage_section_index, long response_index, e_damage_section_response_type response_type);
void object_damage_constraints(long object_index, word broken_constraints, word loosened_constraints);
void object_kill_instantly(long object_index, bool silent, bool no_statistics, bool bypass_cheats, s_damage_owner const *damage_owner);
void object_cause_fatal_damage_aftermath(long object_index);
void object_scripting_cannot_die(long object_index, bool cannot_die);
bool object_scripting_vitality_pinned(long object_index);
#ifdef OPENH2_NATIVE
/* port: check the model's targets before placing the object. */
bool damage_model_targets_valid(struct tag_block const &targets);
#endif
void damage_data_new(s_damage_data *damage_data, long definition_index);
void damage_compute_damage_owner_from_object_index(long object_index, s_damage_owner *damage_owner);
void object_cause_damage(s_damage_data *damage_data, long object_index, short node_index, short region_index, short material_index, real_vector3d const *object_normal);
void object_cause_damage_simple(s_damage_data *damage_data, long object_index);
long area_of_effect_cause_damage(s_damage_data *damage_data, long ignore_object_index);
void damage_effect_new_on_object(long object_index, long damage_effect_definition_index);

/* ---------- globals */

extern bool debug_damage;
extern bool debug_damage_radius;
extern bool debug_damage_verbose;
extern bool debug_player_damage;

#endif // __DAMAGE_H__
