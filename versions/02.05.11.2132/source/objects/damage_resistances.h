#ifndef __DAMAGE_RESISTANCES_H__
#define __DAMAGE_RESISTANCES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* damage_resistance.flags, s_model_damage_info.flags */
enum
{
	_damage_resistance_takes_shield_damage_for_children_bit = 0,
	_damage_resistance_takes_body_damage_for_children_bit,
	_damage_resistance_always_shields_friendly_damage_bit,
	_damage_resistance_children_take_area_damage_bit,
	_damage_resistance_parent_never_takes_body_damage_for_us_bit,
	_damage_resistance_only_hurt_by_explosives_bit,
	_damage_resistance_only_hurt_while_occupied_bit,
	NUMBER_OF_DAMAGE_RESISTANCE_FLAGS
};

/* damage_material.flags */
enum
{
	_damage_material_head_bit = 0,
	NUMBER_OF_DAMAGE_MATERIAL_FLAGS
};

/* damage_region.flags */
enum
{
	_object_region_lives_until_object_dies_bit = 0,
	_object_region_forces_object_to_die_bit,
	_object_region_dies_when_object_dies_bit,
	_object_region_dies_when_object_is_damaged_bit,
	_object_region_missing_when_shield_is_zero_bit,
	_object_region_inhibits_melee_attack_bit,
	_object_region_inhibits_ranged_attack_bit,
	_object_region_inhibits_walking_bit,
	_object_region_forces_drop_weapon_bit,
	_object_region_head_destroyed_scream_bit,
	NUMBER_OF_DAMAGE_REGION_FLAGS
};

/* ---------- forward declarations */

enum string_id;
struct s_model_definition;

/* ---------- types */

struct damage_material
{
	char name[32];
	unsigned long flags;
	short type;
	word pad;
	real shield_leak_fraction;
	real shield_damage_multiplier;
	real shield_unused[3];
	real body_damage_multiplier;
	long body_unused[2];
};

struct damage_permutation
{
	c_old_string_id name;
};

struct damage_modifier
{
	long unused[13];
};

struct damage_region
{
	c_old_string_id name;
	unsigned long flags;
	long pad;
	real damage_threshold;
	long unused[3];
	tag_reference destroyed_effect;
	tag_block permutations;                       /* damage_permutation */
};

struct damage_node
{
	short damage_part;
	short pad02;
	long unused04[3];
};

/* how a model took damage before it had damage sections: see s_model_damage_info */
struct damage_resistance
{
	unsigned long flags;
	short indirect_damage_material_index;
	word pad2;
	real maximum_body_vitality;
	real body_system_shock;
	long body_vitality_unused[6];
	real body_stun_unused[7];
	real friendly_damage_resistance;
	long friendly_damage_unused[2];
	long body_unused[8];
	tag_reference localized_damage_effect;
	real area_damage_effect_threshold;
	tag_reference area_damage_effect;
	real body_damaged_effect_threshold;
	tag_reference body_damaged_effect;
	tag_reference body_depleted_effect;
	real body_destroyed_threshold;
	tag_reference body_destroyed_effect;
	real maximum_shield_vitality;
	word pad0;
	short old_shield_material_type;
	string_id shield_global_material_type;
	s_global_material_index runtime_shield_global_material_index;
	long shield_vitality_unused1[4];
	short shield_failure_function;
	word pad1;
	real shield_failure_threshold;
	real maximum_shield_failure;
	long shield_failure_unused[4];
	real minimum_shield_stun_damage;
	real shield_stun_time;
	real shield_recharge_time;
	real shield_recharge_unused[4];
	long shield_unused[24];
	real shield_damaged_effect_threshold;
	tag_reference shield_damaged_effect;
	tag_reference shield_depleted_effect;
	tag_reference shield_recharging_effect;
	unsigned long unused2[2];
	real runtime_shield_recharge_velocity;
	unsigned long unused[25];
	tag_block nodes;                              /* damage_node */
	tag_block materials;                          /* damage_material */
	tag_block regions;                            /* damage_region */
	tag_block modifiers;                          /* damage_modifier */
};

/* ---------- globals */

extern string_id damage_part_string_id_list[];

#ifdef TAG_BUILD
extern tag_block_definition global_damage_materials_old_block;
extern tag_block_definition global_damage_modifiers_block;
extern tag_block_definition global_damage_nodes_block;
extern tag_block_definition global_damage_regions_block;
extern tag_block_definition global_damage_resistance_block;
extern flags_definition global_damage_resistance_flags_definition;
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
bool damage_resistance_build_nodes(s_model_definition const *model, tag_block *nodes);
#endif

#endif // __DAMAGE_RESISTANCES_H__
