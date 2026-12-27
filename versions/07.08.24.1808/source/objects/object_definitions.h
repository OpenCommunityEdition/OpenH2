#ifndef __OBJECT_DEFINITIONS_H__
#define __OBJECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"
#include "math/function_definitions.h"
#include "math/color_math.h"

/* ---------- constants */

enum e_object_definition_flags
{
	_object_does_not_cast_shadow_bit = 0,
	_object_searches_lightmaps_on_failure_bit,
	_object_preserves_damage_owner_bit,
	_object_not_pathfinding_obstacle_bit,
	_object_is_extension_of_parent_bit,
	_object_cannot_cause_collision_damage_bit,
	_object_early_mover_bit,
	_object_early_mover_localized_physics_bit,
	_object_use_fake_lightprobe_bit,
	_object_scales_attachments_bit,
	_object_inherit_player_appearance_bit,
	_object_dead_bipeds_cannot_localize_bit,
	_object_attach_to_clusters_using_dynamic_light_sphere_bit,
	_object_effects_do_not_spawn_objects_in_multiplayer_bit,
	k_object_definition_flags_count
};

enum
{
	_object_function_invert_bit = 0,
	_object_function_mapping_does_not_control_activation_bit,
	_object_function_always_active_bit,
	_object_function_random_time_offset_bit
};

enum
{
	_object_runtime_scaled_change_colors_bit = 0,
	_object_runtime_user_specified_bounding_sphere_bit
};

enum
{
	_object_ai_properties_destroyable_cover_bit = 0,
	_object_ai_properties_pathfindable_on_destruction_bit,
	_object_ai_properties_dynamic_cover_bit
};

enum
{
	NUMBER_OF_CHANGE_COLOR_REFERENCES = 5
};

/* _object_definition.lightmap_shadow_mode */
enum
{
	_object_lightmap_shadow_mode_default = 0,
	_object_lightmap_shadow_mode_never,
	_object_lightmap_shadow_mode_always
};

/* ---------- macros */

#define object_definition_get(index) ((struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, index))

/* ---------- types */

struct object_attachment_definition
{
	tag_reference type;
	string_id marker_name;
	short change_color_reference;
	word pad;
	string_id primary_scale_function_reference;
	string_id secondary_scale_function_reference;
};

struct object_ai_properties
{
	unsigned long flags;
	string_id type_name;
	long pad0;
	short ai_size;
	short leap_jump_speed;
};

struct _object_definition
{
	short type;
	c_flags_no_init<e_object_definition_flags, unsigned short, k_object_definition_flags_count> flags;
	real bounding_radius;
	real_point3d bounding_offset;
	real acceleration_scale;
	short lightmap_shadow_mode;
	byte sweetener_size;
	byte pad;
	unsigned long runtime_flags;
	real dynamic_light_bounding_sphere_radius;
	real_point3d dynamic_light_bounding_sphere_offset;
	string_id default_model_variant;
	tag_reference model;
	tag_reference crate_object;
	tag_reference modifier_shader;
	tag_reference creation_effect;
	tag_reference material_effects;
	tag_block ai_properties;                      /* object_ai_properties */
	tag_block functions;                          /* s_object_function_definition */
	real apply_collision_damage_scale;
	real minimum_game_acceleration;
	real maximum_game_acceleration;
	real minimum_game_scale;
	real maximum_game_scale;
	real minimum_absolute_acceleration;
	real maximum_absolute_acceleration;
	real minimum_absolute_scale;
	real maximum_absolute_scale;
	short hud_text_message_index;
	word pad1;
	tag_block attachments;                        /* object_attachment_definition */
	tag_block widgets;                            /* object_definition_widget */
#ifdef TAG_BUILD
	tag_block old_functions;                      /* s_old_object_function_definition */
#else
	tag_block old_functions;
#endif
	tag_block change_colors;                      /* object_change_color_definition */
	tag_block predicted_resources;
};

/* Every kind of object starts like this. */
struct object_definition
{
	_object_definition object;
};

struct object_definition_widget
{
	tag_reference type;
};

struct s_object_function_definition
{
	unsigned long flags;
	string_id import_name;
	string_id export_name;
	string_id turn_off_with_function_name;
	real lower_bound;
	c_function_definition function;
	string_id scale_by;
};

struct object_change_color_initial_permutation
{
	real weight;
	real_rgb_color color_lower_bound;
	real_rgb_color color_upper_bound;
	string_id variant_name;
};

struct object_change_color_function
{
	long pad;
	unsigned long scale_flags;
	real_rgb_color color_lower_bound;
	real_rgb_color color_upper_bound;
	string_id darken_by;
	string_id scaled_by;
};

struct object_change_color_definition
{
	tag_block initial_permutations;               /* object_change_color_initial_permutation */
	tag_block functions;                          /* object_change_color_function */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern enum_definition global_object_change_color_enum;
extern flags_definition global_rgb_interpolation_flags;
#endif

#endif // __OBJECT_DEFINITIONS_H__
