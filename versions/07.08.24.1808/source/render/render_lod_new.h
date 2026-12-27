#ifndef __RENDER_LOD_NEW_H__
#define __RENDER_LOD_NEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/render_model_definitions.h"

/* ---------- constants */

enum
{
	MAXIMUM_RENDER_MODELS_PER_OBJECT = 5
};

/* The shaders that are drawn over an object. */
enum e_render_object_effect_shader
{
	_render_object_effect_shader_shield_damage = 0,
	_render_object_effect_shader_active_camouflage,
	_render_object_effect_shader_overshield,
	_render_object_effect_shader_hologram,
	k_number_of_render_object_effects
};

enum e_render_object_effect_flags
{
	_render_object_effect_shield_damage_bit = 0,
	_render_object_effect_active_camouflage_bit,
	_render_object_effect_sort_as_transparent_bit,
	_render_object_effect_merge_nothing_bit,
	_render_object_effect_merge_everything_bit,
	_render_object_effect_overshield_bit,
	_render_object_effect_prt_bit,
	_render_object_effect_hologram_bit,
	k_render_object_effect_flags_count
};

/* ---------- forward declarations */

struct shader_extern_info;
union real_point3d;

/* ---------- types */

struct render_lod_info
{
	c_static_array<long, MAXIMUM_RENDER_MODELS_PER_OBJECT> skinning_memory_index;
	c_static_array<long, MAXIMUM_RENDER_MODELS_PER_OBJECT> region_count;
	c_static_array<byte, MAXIMUM_RENDER_MODELS_PER_OBJECT> skinning_matrix_count;
	c_static_array<long, MAXIMUM_RENDER_MODELS_PER_OBJECT> object_index;
	c_static_array<shader_extern_info *, MAXIMUM_RENDER_MODELS_PER_OBJECT> render_info;
	c_static_array<long, MAXIMUM_RENDER_MODELS_PER_OBJECT> render_model_index;
	c_static_array<bool, MAXIMUM_RENDER_MODELS_PER_OBJECT> first_person_scale_hack;
	byte region_section_indices[MAXIMUM_RENDER_MODELS_PER_OBJECT][MAXIMUM_REGIONS_PER_MODEL];
	word region_zsort_offset_enums[MAXIMUM_RENDER_MODELS_PER_OBJECT][MAXIMUM_REGIONS_PER_MODEL];
	short render_model_count;
	short level_of_detail;
	short lightmap_object_index;
	bool first_person;
	unsigned long effect_flags;
	c_static_array<long, k_number_of_render_object_effects> effect_shader_indices;
	c_static_array<real, k_number_of_render_object_effects> effect_amounts;
};

/* ---------- prototypes */

long render_lod_new_get_section_shader_override(render_lod_info *info, short index);
void render_lod_new_get_model_info(long object_index, long collection_type, real lod_distance, real screen_pixels, render_lod_info *info, real_point3d const *object_center, bool ignore_first_person, bool sky);
void render_lod_new_compute_alpha_and_shadow_alpha(long object_index, real lod_distance, byte *desired_model_alpha, byte *desired_shadow_alpha);

#endif // __RENDER_LOD_NEW_H__
