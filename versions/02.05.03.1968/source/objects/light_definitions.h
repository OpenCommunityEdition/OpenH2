#ifndef __LIGHT_DEFINITIONS_H__
#define __LIGHT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define LIGHT_DEFINITIONS_H "..\\..\\source\\objects\\light_definitions.h"

/* light_definition.flags */
enum
{
	_light_no_illumination_bit = 0,
	_light_no_specular_bit,
	_light_force_cast_environment_shadows_through_portals_bit,
	_light_no_shadow_bit,
	_light_force_frustum_visibility_on_small_lights_bit,
	_light_render_first_person_only_bit,
	_light_is_first_person_flashlight_bit,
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

/* light_gel_parameters.specular_mask */
enum
{
	_light_specular_mask_default = 0,
	_light_specular_mask_none,
	_light_specular_mask_gel_alpha,
	_light_specular_mask_gel_color,
	NUMBER_OF_LIGHT_SPECULAR_MASKS
};

enum e_light_falloff_geometry
{
	_light_falloff_geometry_default = 0,
	_light_falloff_geometry_directional,
	_light_falloff_geometry_spherical,
	NUMBER_OF_LIGHT_FALLOFF_GEOMETRIES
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
	long unused0[4];
	short geometry_type;
	word pad;
	real size_modifier_lower_bound;
	real size_modifier_upper_bound;
	long unused1[8];
	light_geometry_spherical_parameters spherical;
	long unused2[8];
	light_geometry_frustum_parameters frustum;
	long unused3;
};

struct light_color_parameters
{
	unsigned long interpolation_flags;
	real bloom_lower_bound;
	real bloom_upper_bound;
	real_rgb_color specular_lower_bound;
	real_rgb_color specular_upper_bound;
	real_rgb_color diffuse_lower_bound;
	long unused0;
	real_rgb_color diffuse_upper_bound;
	real brightness_lower_bound;
	real brightness_upper_bound;
	long unused1;
};

struct light_gel_parameters
{
	tag_reference map;                            /* 'bitm' */
	short specular_mask;
	word pad;
	long unused0[3];
	real runtime_aspect_ratio;
	long unused1[20];
};

struct light_falloff_parameters
{
	short falloff_function;
	short diffuse_contrast;
	short specular_contrast;
	short falloff_geometry;                       /* e_light_falloff_geometry */
};

struct light_radiosity_parameters
{
	short default_lightmap_setting;
	word pad;
	real lightmap_half_life;
	real lightmap_light_scale;
	long unused[5];
};

struct light_effect_parameters
{
	real duration;
	word pad;
	short falloff_function;
	long unused[2];
};

struct light_distance_fading_parameters
{
	short illumination_fade;
	short shadow_fade;
};

struct light_definition
{
	unsigned long flags;
	light_geometry_parameters geometry;
	light_color_parameters color;
	light_gel_parameters gel;
	word gel_u_animation_pad;
	short gel_u_animation_function;
	real gel_u_animation_period;
	real gel_u_animation_phase;
	word gel_v_animation_pad;
	short gel_v_animation_function;
	real gel_v_animation_period;
	real gel_v_animation_phase;
	word gel_rotation_animation_pad;
	short gel_rotation_animation_function;
	real gel_rotation_animation_period;
	real gel_rotation_animation_phase;
	long gel_animation_unused[4];
	light_falloff_parameters falloff;
	long falloff_unused[2];
	tag_reference lens_flare;                     /* 'lens' */
	real minimum_bounding_radius;
	long bounding_radius_unused[6];
	light_radiosity_parameters radiosity;
	light_effect_parameters effect;
	light_distance_fading_parameters distance_fading;
	long unused[31];
};

/* ---------- inline code */

inline bool light_type_is_spherical(short light_type)
{
	match_assert(LIGHT_DEFINITIONS_H, 411, (light_type >= 0) && (light_type < NUMBER_OF_LIGHT_TYPES));

	return light_type == _light_type_spherical;
}

#ifdef TAG_BUILD
struct tag_reference_definition;

extern enum_definition light_type_enum_definition;
extern tag_reference_definition global_lens_flare_reference;
#endif

#endif // __LIGHT_DEFINITIONS_H__
