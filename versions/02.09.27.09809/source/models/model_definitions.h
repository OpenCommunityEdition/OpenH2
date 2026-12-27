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
	MAXIMUM_PERMUTATIONS_PER_MODEL_REGION = 32,
	k_maximum_variants_per_model = 64
};

#ifdef TAG_BUILD
enum
{
	MAXIMUM_MATERIALS_PER_MODEL = 32
};
#endif

enum e_model_state
{
	_model_state_default = 0,
	_model_state_minor_damage,
	_model_state_medium_damage,
	_model_state_major_damage,
	_model_state_destroyed,
	k_number_of_model_states
};

enum e_model_state_property_flags
{
	_model_state_property_blurred_bit = 0,
	_model_state_property_very_blurred_bit,
	_model_state_property_shield_inactive_bit,
	k_number_of_model_state_property_flags
};

enum
{
	_model_active_camo_always_on_bit = 0,
	_model_active_camo_always_merge_bit,
	_model_active_camo_never_merge_bit,
	k_number_of_model_flags
};

enum
{
	_model_target_lock_on_human_bit = 0,
	_model_target_lock_on_plasma_bit,
	_model_target_headshot_bit,
	_model_target_vulnerable_bit,
	_model_target_lock_on_plasma_always_bit,
	k_number_of_model_target_lock_on_flags
};

enum
{
	_model_permutation_cannot_be_chosen_randomly_bit = 0,
	k_number_of_model_permutation_flags
};

enum
{
	_damage_section_cosmetic_damage_bit = 0,
	_damage_section_takes_full_damage_when_parent_dies_bit,
	_damage_section_cannot_die_with_riders_bit,
	_damage_section_takes_full_damage_when_parent_destroyed_bit,
	_damage_section_restored_on_resurrection_bit,
	_damage_section_unused5_bit,
	_damage_section_unused6_bit,
	_damage_section_headshottable_bit,
	_damage_section_ignores_shield_bit,
	k_number_of_damage_section_flags
};

enum e_damage_response_flag
{
	_damage_response_forces_object_to_die_bit = 0,
	_damage_response_inhibits_melee_attack_bit,
	_damage_response_inhibits_ranged_attack_bit,
	_damage_response_inhibits_walking_bit,
	_damage_response_forces_drop_weapon_bit,
	_damage_response_destroys_weapon_primary_trigger_bit,
	_damage_response_destroys_weapon_secondary_trigger_bit,
	_damage_response_destroys_object_bit,
	_damage_response_damages_weapon_primary_trigger_bit,
	_damage_response_damages_weapon_secondary_trigger_bit,
	_damage_response_light_damage_left_turn_bit,
	_damage_response_major_damage_left_turn_bit,
	_damage_response_light_damage_right_turn_bit,
	_damage_response_major_damage_right_turn_bit,
	_damage_response_light_damage_engine_bit,
	_damage_response_major_damage_engine_bit,
	_damage_response_forces_object_to_die_no_player_solo_bit,
	_damage_response_causes_detonation_bit,
	_damage_response_fires_on_creation_bit,
	_damage_response_variant_objects_die_bit,
	_damage_response_force_unattached_effects_bit,
	_damage_response_fire_only_under_threshold_bit,
	_damage_response_triggers_special_death_bit,
	_damage_response_fires_on_special_death_bit,
	_damage_response_fires_on_non_special_death_bit,
	k_damage_response_flag_count
};

enum e_damage_response_constraint_damage_type
{
	_damage_response_constraint_damage_type_none = 0,
	_damage_response_constraint_damage_type_destroy_one,
	_damage_response_constraint_damage_type_destroy_all,
	_damage_response_constraint_damage_type_loosen_one,
	_damage_response_constraint_damage_type_loosen_all,
	k_damage_response_constraint_damage_type_count
};

enum
{
	_damage_info_takes_shield_damage_for_children_bit = 0,
	_damage_info_takes_body_damage_for_children_bit,
	_damage_info_always_shields_friendly_damage_bit,
	_damage_info_children_take_area_damage_bit,
	_damage_info_parent_never_takes_body_damage_for_us_bit,
	_damage_info_only_hurt_by_explosives_bit,
	_damage_info_parent_never_takes_shield_damage_for_us_bit,
	_damage_info_cannot_die_from_damage_bit,
	_damage_info_passes_attached_damage_to_riders_bit,
	_damage_info_shield_depletion_is_permanent_bit,
	_damage_info_shield_depletion_force_hard_ping_bit,
	_damage_info_no_ai_damage_bit,
	NUMBER_OF_DAMAGE_INFO_FLAGS
};

/* ---------- macros */

#define model_definition_get(index) ((struct s_model_definition *)tag_get(MODEL_DEFINITION_TAG, index))

/* ---------- types */

struct s_model_level_of_detail
{
	real disappear_distance;
	real begin_fade_distance;
	byte unused08[4];
	real cutoff_distances[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
	word shadow_fade_distance;
	word pad26;
};

struct s_model_damage_info
{
	unsigned long flags;
	string_id global_indirect_material_name;
	short indirect_damage_section_index;
	short pad0a;
	real damage_transfer_percentage_unused;
	byte collision_damage_reporting_type;
	byte response_damage_reporting_type;
	short pad12;
	long unused14[5];
	real maximum_body_vitality;
	real minimum_body_stun_damage;
	real body_stun_time;
	real body_recharge_time;
	real body_recharge_fraction;
	long unused3c[16];
	tag_reference shield_damaged_first_person_shader;
	tag_reference shield_damaged_shader;
	real maximum_shield_vitality;
	string_id global_shield_material_name;
	real minimum_shield_stun_damage;
	real shield_stun_time;
	real shield_recharge_time;
	real shield_damaged_effect_threshold;
	tag_reference shield_damaged_effect;
	tag_reference shield_depleted_effect;
	tag_reference shield_recharging_effect;
	tag_block damage_sections;
	tag_block runtime_nodes;
	c_global_material_type runtime_global_shield_material_type;
	c_global_material_type runtime_global_indirect_material_type;
	real runtime_shield_recharge_velocity;
	real runtime_body_recharge_velocity;
	tag_block damage_seat_infos;
	tag_block damage_constraint_infos;
	tag_reference overshield_first_person_shader;
	tag_reference overshield_shader;
};

struct s_model_damage_section
{
	string_id name;
	unsigned long flags;
	real vitality;
	tag_block instantaneous_health_responses;
	tag_block unused14;
	tag_block unused1c;
	real stun_time;
	real recharge_time;
	real runtime_recharge_velocity;
	string_id resurrection_restored_region_name;
	short runtime_resurrection_restored_region_index;
	short pad36;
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
	word constraint_damage_type;
	unsigned long response_flags;
	real damage_threshold;
	tag_reference transition_effect;
	tag_reference transition_damage_effect;
	s_region_transition transition_region_swap;
	string_id transition_effect_marker_name;
	string_id transition_damage_effect_marker_name;
	real response_delay_seconds;
	tag_reference response_delay_effect;
	string_id response_delay_effect_effect_marker_name;
	string_id constraint_name_or_group_name;
	string_id ejecting_seat_name;
	real skip_fraction;
	string_id destroyed_child_object_marker_name;
	real total_damage_threshold;
};

struct s_damage_seat_info
{
	string_id seat_label;
	real direct_damage_to_rider_scale;
	real damage_transfer_fall_off_radius;
	real maximum_transfer_damage_scale;
	real minimum_transfer_damage_scale;
};

struct s_damage_constraint_info
{
	string_id physics_model_constraint_name;
	string_id constraint_name;
	string_id constraint_group_name;
	real group_probability_scale;
	short runtime_constraint_type;
	short runtime_constraint_index;
};

struct s_damage_node
{
	short damage_part;
	short pad02;
	long unused04[3];
};

struct s_model_definition
{
	tag_reference render_model;
	tag_reference collision_model;
	tag_reference animation_graph;
	tag_reference physics;
	tag_reference physics_model;
	s_model_level_of_detail level_of_detail;
	tag_block variants;
	tag_block materials;
	tag_block damage_info;
	tag_block targets;
	tag_block runtime_regions;
	tag_block runtime_nodes;
	unsigned long runtime_node_list_checksum;
	tag_block model_object_data;
	tag_reference default_dialogue;
	tag_reference unused94;
	unsigned long flags;
	string_id default_dialogue_sound_effect_id;
	c_static_flags<MAXIMUM_NODES_PER_MODEL> render_only_node_flags;
	c_static_flags<MAXIMUM_NODES_PER_MODEL> sections_requiring_render_only_nodes;
	unsigned long private_flags;
	tag_block scenario_load_parameters;
	tag_reference hologram_shader;
	string_id hologram_control_function;
};

struct s_model_variant
{
	string_id name;
	char runtime_variant_region_indices[MAXIMUM_REGIONS_PER_MODEL];
	tag_block regions;
	tag_block objects;
	byte unused24[8];
	string_id dialogue_sound_effect_id;
	tag_reference dialogue;
};

struct s_model_variant_region
{
	string_id region_name;
	char runtime_region_index;
	byte flags;
	short parent_variant_index;
	tag_block permutations;
	short sort_offset;
	short pad12;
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
	byte state_property_flags;
	word state;
	tag_reference looping_effect;
	string_id looping_effect_marker_name;
	real initial_probability;
};

struct s_model_variant_object
{
	string_id parent_marker_name;
	string_id child_marker_name;
	tag_reference child_object;
};

struct s_model_material
{
	string_id name;
	word unused_flags;
	short damage_section_index;
	short runtime_collision_material_index;
	short runtime_damage_material_index;
	string_id global_material_name;
	c_global_material_type runtime_material_type;
	short pad12;
};

struct s_model_target_lock_on_data
{
	unsigned long flags;
	real lock_on_distance;
};

struct s_model_target
{
	string_id marker_name;
	real size;
	real cone_angle;
	short damage_section_index;
	short variant_index;
	real targeting_relevance;
	s_model_target_lock_on_data lock_on_data;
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

struct s_model_object_data
{
	short bounding_sphere_type;
	short pad02;
	real_point3d bounding_sphere_offset;
	real bounding_sphere_radius;
};

/* ---------- globals */

extern char const *global_model_state_names[k_number_of_model_states];

#endif // __MODEL_DEFINITIONS_H__
