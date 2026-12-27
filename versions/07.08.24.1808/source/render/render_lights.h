#ifndef __RENDER_LIGHTS_H__
#define __RENDER_LIGHTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The flags of the light that is being rendered. */
enum
{
	_global_render_light_is_spherical_bit = 0,
	_global_render_light_has_specular_bit,
	_global_render_light_casts_shadows_bit,
	_global_render_light_shadow_3_tap_bit,
	_global_render_light_is_lightmap_bit,
	_global_render_light_is_self_shadowing_bit,
	_global_render_light_is_cinematic_shadow_bit
};

/* The implementations of the shader passes that draw the light. */
enum
{
	_shadow_buffer_generate_implementation_skinned_lightmap = 0,
	_shadow_buffer_generate_implementation_skinned,
	_shadow_buffer_generate_implementation_rigid,
	_shadow_buffer_generate_implementation_skinned_cinematic_shadow /* the name is a guess */
};

enum
{
	_shadow_buffer_apply_implementation_1_tap = 0,
	_shadow_buffer_apply_implementation_3_tap,
	_shadow_buffer_apply_implementation_no_shadow,
	_shadow_buffer_apply_implementation_lightmap_self_shadow,
	_shadow_buffer_apply_implementation_lightmap,
	_shadow_buffer_apply_implementation_cinematic = 6
};

enum
{
	_lightaccum_implementation_specular = 0,
	_lightaccum_implementation_spherical,
	_lightaccum_implementation_shadowed,
	_lightaccum_implementation_diffuse,
	_lightaccum_implementation_first_person
};

enum
{
	_lightaccum_specular_implementation_spherical = 0
};

/* ---------- forward declarations */

enum string_id;
class c_visibility_collection;
struct light_geometry;
struct light_state;

/* ---------- prototypes */

long render_light_get_implementation_shadow_buffer_apply(bool specular, bool receives_shadows, bool first_person);
long render_light_get_implementation_lightaccum(bool specular, bool receives_shadows, bool first_person);
long render_light_get_implementation_lightaccum_specular(bool specular, bool receives_shadows);
void render_light_set_cinematic_shadow(bool enable, long object_index, string_id marker_id, real radius);
void render_dynamic_light(long light_index, light_state const *state, long definition_index, long object_index, long ultimate_parent_object_index, light_geometry const *geometry, c_visibility_collection *collection, bool cast_shadows, real light_scale);
void render_lights_profile_reset(long scene_light_count);
bool render_lights_should_render_light(long light_index, light_geometry *geometry);
void render_light_visibility_postprocess(c_visibility_collection *collection, long light_index, long definition_index, long object_index, long ultimate_parent_object_index, bool spherical, bool *cast_shadows);
void render_lights_new(void);
void render_lightmap_shadows(long depth_range);
void hs_enable_cinematic_lightmap_shadow(void);
void hs_disable_cinematic_lightmap_shadow(void);
void enable_render_light_suppressor(void);
void disable_render_light_suppressor(void);
void global_render_light_flags_enable(void);
void global_render_light_flags_disable(void);
void global_render_light_set_flag(long flag, bool value);
bool global_render_light_get_flag(long flag);
bool render_light_requires_secondary_layer(void);
bool render_light_is_active_according_to_first_third_person_flags(long light_index);
long render_light_get_implementation_shadow_buffer_generate(bool skinned, bool first_person);

/* ---------- globals */

extern bool debug_lights;
extern bool debug_light_passes;
extern bool render_default_lighting;
extern bool render_lights_specular_fade_disable;
extern bool k_render_debug_lightmap_shadows;
extern bool k_render_shadow_force_self_shadow;
extern bool render_default_lighting_at_console;
extern bool render_default_lighting_automatic;
extern long render_light_restrict_by_light_index;
extern bool render_light_traversal;

#endif // __RENDER_LIGHTS_H__
