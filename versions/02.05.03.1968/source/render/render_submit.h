#ifndef __RENDER_SUBMIT_H__
#define __RENDER_SUBMIT_H__
#pragma once

/* ---------- headers */

#include "rasterizer/rasterizer_primitive.h"

/* ---------- constants */

/* Named after the strings in render_scene_type_names and geometry_type_names. */
enum
{
	_render_submit_profile_type_visible = _render_scene_type_visible,
	_render_submit_profile_type_lit,
	_render_submit_profile_type_shadow_casting,
	k_renders_submit_profile_type_count
};

enum
{
	_render_submit_geometry_type_models = 0,
	_render_submit_geometry_type_environment,
	_render_submit_geometry_type_transparent,
	_render_submit_geometry_type_shadows,
	_render_submit_geometry_type_particles,
	_render_submit_geometry_type_sky,
	k_render_submit_geometry_type_count
};

enum
{
	_render_submit_attribute_count = 0,
	_render_submit_attribute_primitives,
	_render_submit_attribute_calls,
	_render_submit_attribute_indices,
	k_render_submit_attribute_count
};

/* ---------- types */

/* The user data of the primitives of a model. */
union u_render_submit_model_part
{
	struct
	{
		unsigned long rendered_model_index : 12;
		unsigned long section_index : 10;
		unsigned long part_index : 6;
		unsigned long region_index : 4;
	};
	long user_data;
};

/* ---------- prototypes */

void render_submit_profile_reset(void);
unsigned long render_submit_profile_get(long scene_type, long geom_type, long attribute);
void render_submit_profile_render(void);
void render_submit_profile_increment(long scene_type, long geom_type, long attribute);
void render_submit_profile_add(long scene_type, long geom_type, long attribute, long amount);
void render_submit_dynamic_geometry(long scene_type, long shader_index, long global_lighting_model_index, rasterizer_primitive_rasterize_function rasterize, long user_data);
void render_submit_scene(long scene_type);

/* ---------- globals */

extern bool render_submit_profile_enabled;
extern long global_lighting_model;
extern bool render_submit_unordered_enabled;

#endif // __RENDER_SUBMIT_H__
