#ifndef __LIGHT_DEFINITIONS_H__
#define __LIGHT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define LIGHT_DEFINITIONS_H "e:\\h2v\\main\\source\\objects\\light_definitions.h"

/* light_definition.flags */
enum
{
	_light_no_illumination_bit = 0,
	_light_no_specular_bit,
	_light_force_cast_environment_shadows_through_portals_bit,
	_light_no_shadow_bit,
	_light_force_frustum_visibility_on_small_lights_bit,
	_light_render_first_person_only_bit,
	_light_render_third_person_only_bit,
	_light_dont_fade_active_camouflage_bit,
	_light_render_in_multiplayer_override_bit,
	_light_animated_gel_bit,
	_light_only_in_dynamic_environment_map_bit,
	_light_ignore_parent_object_bit,
	_light_dont_shadow_parent_bit,
	_light_ignore_all_parents_bit,
	_light_march_milestone_hack_bit,
	_light_force_inside_world_bit,
	_light_environment_doesnt_cast_stencil_shadows_bit,
	_light_objects_dont_cast_stencil_shadows_bit,
	_light_first_person_move_to_camera_bit,
	_light_texture_camera_gel_bit,
	_light_framerate_killer_bit,
	_light_render_in_splitscreen_bit,
	_light_only_on_parent_bipeds_bit,
	NUMBER_OF_LIGHT_DEFINITION_FLAGS
};

enum
{
	_light_type_spherical = 0,
	_light_type_orthogonal,
	_light_type_projective,
	_light_type_pyramid,
	NUMBER_OF_LIGHT_TYPES
};

/* light_geometry_parameters.shadow_tap_bias. */
enum
{
	_light_shadow_tap_bias_3_tap = 0,
	_light_shadow_tap_bias_unused,
	_light_shadow_tap_bias_1_tap,
	NUMBER_OF_LIGHT_SHADOW_TAP_BIASES
};

/* light_radiosity_parameters.default_lightmap_setting */
enum
{
	_light_default_lightmap_setting_dynamic = 0,
	_light_default_lightmap_setting_mixed,
	_light_default_lightmap_setting_static,
	NUMBER_OF_LIGHT_DEFAULT_LIGHTMAP_SETTINGS
};

/* The members of light_distance_fading_parameters. */
enum
{
	_light_distance_fading_very_far = 0,
	_light_distance_fading_far,
	_light_distance_fading_medium,
	_light_distance_fading_close,
	_light_distance_fading_very_close,
	k_number_of_light_distance_fadings
};

/* light_animation_parameters.flags */
enum
{
	_light_animation_synchronized_bit = 0,
	NUMBER_OF_LIGHT_ANIMATION_FLAGS
};

/* light_falloff_parameters.falloff_geometry */
enum e_light_falloff_geometry
{
	_light_falloff_geometry_default = 0,
	_light_falloff_geometry_directional,
	_light_falloff_geometry_spherical
};

/* ---------- macros */

#define light_definition_get(index) ((struct light_definition *)tag_get(LIGHT_DEFINITION_TAG, index))

/* ---------- types */

struct light_geometry_spherical_parameters
{
	real diffuse_radius;
	real specular_radius;
};

struct light_geometry_frustum_parameters
{
	real near_width;
	real height_scale;
	real field_of_view;
	real falloff_distance;
	real cutoff_distance;
};

struct light_geometry_parameters
{
	short geometry_type;
	word pad;
	real size_modifier_lower_bound;
	real size_modifier_upper_bound;
	real shadow_quality_bias;
	word shadow_tap_bias;
	word pad1;
	light_geometry_spherical_parameters spherical;
	light_geometry_frustum_parameters frustum;
};

struct light_color_parameters
{
	unsigned long interpolation_flags;
	real bloom_lower_bound;
	real bloom_upper_bound;
	real_rgb_color specular_lower_bound;
	real_rgb_color specular_upper_bound;
	real_rgb_color diffuse_lower_bound;
	real_rgb_color diffuse_upper_bound;
	real brightness_lower_bound;
	real brightness_upper_bound;
};

struct light_gel_parameters
{
	tag_reference map;                            /* 'bitm' */
	short specular_mask;
	word pad;
	real runtime_aspect_ratio;
};

struct light_falloff_parameters
{
	short falloff_function;
	short diffuse_contrast;
	short specular_contrast;
	short falloff_geometry;
};

struct light_radiosity_parameters
{
	short default_lightmap_setting;
	word pad;
	real lightmap_half_life;
	real lightmap_light_scale;
};

struct light_effect_parameters
{
	real duration;
	word pad;
	short falloff_function;
};

struct light_distance_fading_parameters
{
	short illumination_fade;
	short shadow_fade;
	short specular_fade;
	word pad;
};

struct light_brightness_animation_parameters
{
	c_function_definition function;
};

struct light_color_animation_parameters
{
	c_function_definition function;
};

struct light_gel_animation_parameters
{
	c_function_definition x_function;
	c_function_definition y_function;
};

struct light_animation_parameters
{
	unsigned long flags;
	tag_block brightness_animations;              /* light_brightness_animation_parameters */
	tag_block color_animations;                   /* light_color_animation_parameters */
	tag_block gel_animations;                     /* light_gel_animation_parameters */
};

struct light_definition
{
	unsigned long flags;
	light_geometry_parameters geometry;
	light_color_parameters color;
	light_gel_parameters gel;
	light_falloff_parameters falloff;
	tag_reference lens_flare;                     /* 'lens' */
	real minimum_bounding_radius;
	tag_reference light_volume;                   /* 'MGS2' */
	light_radiosity_parameters radiosity;
	light_effect_parameters effect;
	light_distance_fading_parameters distance_fading;
	light_animation_parameters animation;
	tag_reference shader;                         /* 'shad' */
};

/* ---------- inline code */

inline bool light_type_is_spherical(short light_type)
{
	match_assert(LIGHT_DEFINITIONS_H, 402, (light_type >= 0) && (light_type < NUMBER_OF_LIGHT_TYPES));

	return light_type == _light_type_spherical;
}

#endif // __LIGHT_DEFINITIONS_H__
