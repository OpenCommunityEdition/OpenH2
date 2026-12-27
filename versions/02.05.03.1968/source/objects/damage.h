#ifndef __DAMAGE_H__
#define __DAMAGE_H__
#pragma once

/* ---------- headers */

#include "game/materials.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* damage_data.flags */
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
	NUMBER_OF_DAMAGE_DATA_FLAGS
};

/* what object_cause_damage did to an object */
enum
{
	_object_being_damaged_body_depleted_bit = 0,
	_object_being_damaged_region_destroyed_bit,
	_object_being_damaged_body_destroyed_bit,
	_object_being_damaged_shield_depleted_bit,
	_object_being_damaged_by_friendly_bit,
	_object_being_damaged_multiplied_by_difficulty_bit,
	_object_being_damaged_killed_instantly_bit,
	_object_being_damaged_force_hard_ping_bit,
	NUMBER_OF_OBJECT_BEING_DAMAGED_FLAGS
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

/* ---------- forward declarations */

enum string_id;
struct projectile_material_response_definition;
union real_vector3d;

/* ---------- types */

struct damage_data
{
	long definition_index;
	unsigned long flags;
	long owner_player_index;
	long owner_object_index;
	short owner_team_index;
	location location;
	real_point3d origin;
	real_point3d epicenter;
	real_vector3d direction;
	real scale;
	real multiplier;
	real material_effect_scale;
	s_global_material_index global_material_index;
	projectile_material_response_definition const *material_response;
};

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
void object_damage_update(long object_index);
bool object_restore_body(long object_index);
void object_deplete_body(long object_index);
void object_deplete_shield(long object_index);
bool object_double_charge_shield(long object_index);
void object_can_take_damage(long object_list_index);
void object_cannot_take_damage(long object_list_index);
void object_set_ranged_attack_inhibited(long object_index, bool inhibited);
void object_set_melee_attack_inhibited(long object_index, bool inhibited);
void object_get_material(long object_index, long collision_material_index, short *model_material_index, s_global_material_index *global_material_index);
void damage_control_get(char const *name);
void damage_control_set(char const *name, bool value);
void render_debug_object_damage(void);
void damage_data_new(damage_data *damage_data, long definition_index);
void object_cause_damage(damage_data *damage_data, long object_index, short node_index, short region_index, short material_index, real_vector3d const *object_normal);
void object_cause_damage_simple(damage_data *damage_data, long object_index);
void area_of_effect_cause_damage(damage_data *damage_data, long unlucky_object_index);
bool area_effect_damages_object(long object_index, damage_data *damage_data);

/* ---------- globals */

extern bool debug_damage;
extern bool debug_damage_disable_damage_info;
extern bool debug_damage_verbose;

#endif // __DAMAGE_H__
