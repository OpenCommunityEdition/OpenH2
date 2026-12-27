#ifndef __MODEL_DEFINITIONS_H__
#define __MODEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/render_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MODEL_ROOT_NODE_INDEX = 0,
	k_maximum_variants_per_model = 64,
	MAXIMUM_DAMAGE_SECTIONS_PER_MODEL = 16,
	MAXIMUM_RESPONSES_PER_DAMAGE_SECTION = 16
};

enum e_model_state
{
	_model_state_default = 0,
	_model_state_minor_damage,
	_model_state_medium_damage,
	_model_state_major_damage,
	_model_state_destroyed,
	_model_state_blurred,
	_model_state_very_blurred,
	_model_state_shield_active,
	_model_state_shield_inactive,
	k_number_of_model_states
};

/* s_model_level_of_detail.shadow_fade_distance */
enum
{
	_model_shadow_fade_at_super_low = 0,
	_model_shadow_fade_at_low,
	_model_shadow_fade_at_medium,
	_model_shadow_fade_at_high,
	_model_shadow_fade_at_super_high,
	_model_shadow_fade_never,
	k_number_of_model_shadow_fade_distances
};

/* s_model_variant_region.runtime_flags */
enum
{
	_model_variant_region_inherited_bit = 0,
	k_number_of_model_variant_region_runtime_flags
};

/* s_model_variant_permutation.flags */
enum
{
	_model_variant_permutation_copy_states_to_all_permutations_bit = 0,
	k_number_of_model_variant_permutation_flags,

	/* set by the postprocessing */
	_model_variant_permutation_inherited_bit = k_number_of_model_variant_permutation_flags
};

enum
{
	_model_permutation_cannot_be_chosen_randomly_bit = 0,
	k_number_of_model_permutation_flags
};

enum
{
	_damage_section_absorbs_body_damage_bit = 0,
	_damage_section_lives_until_object_dies_bit,
	_damage_section_forces_object_to_die_bit,
	_damage_section_dies_when_object_dies_bit,
	_damage_section_dies_when_object_is_damaged_bit,
	_damage_section_disappears_when_shield_is_off_bit,
	_damage_section_causes_head_maimed_scream_bit,
	_damage_section_headshottable_bit,
	_damage_section_ignores_shield_bit,
	k_number_of_damage_section_flags
};

/* s_instantaneous_damage_response.damage_response_type */
enum
{
	_damage_response_type_all_damage = 0,
	_damage_response_type_area_effect_damage,
	_damage_response_type_local_damage,
	k_damage_response_type_count
};

/* s_instantaneous_damage_response.response_flags */
enum
{
	_damage_response_forces_object_to_die_bit = 0,
	_damage_response_inhibits_melee_attack_bit,
	_damage_response_inhibits_ranged_attack_bit,
	_damage_response_inhibits_walking_bit,
	_damage_response_forces_drop_weapon_bit,
	k_damage_response_flag_count
};

/* ---------- macros */

#define model_definition_get(index) ((struct s_model_definition *)tag_get(MODEL_DEFINITION_TAG, index))

/* ---------- types */

struct s_model_level_of_detail
{
	real disappear_distance;
	real begin_fade_distance;
	long pad08;
	real cutoff_distances[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
	word shadow_fade_distance;
	word pad26;
};

struct s_model_damage_info
{
	unsigned long flags;                          /* _damage_resistance_... */
	string_id global_indirect_material_name;
	real maximum_body_vitality;
	real body_system_shock;
	real friendly_damage_resistance;
	tag_reference localized_damage_effect;
	real area_damage_effect_threshold;
	tag_reference area_damage_effect;
	real body_damaged_effect_threshold;
	tag_reference body_damaged_effect;
	tag_reference body_depleted_effect;
	real body_destroyed_threshold;
	tag_reference body_destroyed_effect;
	real maximum_shield_vitality;
	string_id global_shield_material_name;
	real minimum_shield_stun_damage;
	real shield_stun_time;
	real shield_recharge_time;
	real shield_damaged_effect_threshold;
	tag_reference shield_damaged_effect;
	tag_reference shield_depleted_effect;
	tag_reference shield_recharging_effect;
	tag_block damage_sections;                    /* s_model_damage_section */
	tag_block nodes;                              /* damage_node */
	s_global_material_index runtime_global_shield_material_index;
	s_global_material_index runtime_global_indirect_material_index;
	real runtime_shield_recharge_velocity;
};

struct s_model_damage_section
{
	string_id name;
	unsigned long flags;
	real vitality;
	tag_block instantaneous_responses;            /* s_instantaneous_damage_response */
	long unused18[3];
	long unused24[3];
};

struct s_region_transition
{
	string_id region_name;
	short new_state;
	short runtime_region_index;
};

struct s_instantaneous_damage_response
{
	word damage_response_type;
	word pad;
	unsigned long response_flags;
	real damage_threshold;
	tag_reference transition_effect;
	s_region_transition transition_region_swap;
	string_id transition_effect_marker_name;
};

struct s_model_definition
{
	tag_reference render_model;
	tag_reference collision_model;
	tag_reference animation_graph;
	tag_reference physics;
	tag_reference physics_model;
	s_model_level_of_detail level_of_detail;
	tag_block variants;                           /* s_model_variant */
	tag_block materials;                          /* s_model_material */
	tag_block damage_info;                        /* s_model_damage_info */
	tag_block old_damage_info;                    /* damage_resistance */
	tag_block runtime_regions;                    /* s_model_region */
	tag_block runtime_nodes;                      /* s_model_node */
	unsigned long runtime_node_list_checksum;
};

struct s_model_variant
{
	string_id name;
	char runtime_variant_region_indices[MAXIMUM_REGIONS_PER_MODEL];
	tag_block regions;
};

struct s_model_variant_region
{
	string_id region_name;
	char runtime_region_index;
	byte runtime_flags;
	short parent_variant_index;
	tag_block permutations;
};

struct s_model_variant_permutation
{
	string_id permutation_name;
	char runtime_permutation_index;
	byte flags;
	short pad06;
	real probability;
	tag_block states;
	byte unused14[12];
};

struct s_model_variant_state
{
	string_id permutation_name;
	char runtime_permutation_index;
	byte pad05;
	word state;
};

struct s_model_material
{
	string_id name;
	short old_material_type;
	short damage_section_index;
	short runtime_collision_material_index;
	short runtime_damage_material_index;
	string_id global_material_name;
	s_global_material_index runtime_material_index;
};

struct s_model_region
{
	string_id name;
	char collision_region_index;
	char physics_region_index;
	short pad06;
	tag_block permutations;
};

struct s_model_permutation
{
	string_id name;
	byte flags;
	char collision_permutation_index;
	char physics_permutation_index;
	byte pad07;
};

struct s_model_node
{
	string_id name;
	short parent_node_index;
	short first_child_node_index;
	short next_sibling_node_index;
	short pad0a;
	real_point3d default_translation;
	real_quaternion default_rotation;
	real_matrix4x3 default_inverse_matrix;
};

/* ---------- globals */

extern char const *global_model_state_names[k_number_of_model_states];

#endif // __MODEL_DEFINITIONS_H__
