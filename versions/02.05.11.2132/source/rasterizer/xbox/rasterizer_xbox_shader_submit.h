#ifndef __RASTERIZER_XBOX_SHADER_SUBMIT_H__
#define __RASTERIZER_XBOX_SHADER_SUBMIT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* indices into the global_vertex_shaders of the rasterizer globals */
enum e_rasterizer_global_vertex_shader
{
	_rasterizer_global_vertex_shader_bloom_point_sprite = 0,
	_rasterizer_global_vertex_shader_convolution,
	_rasterizer_global_vertex_shader_debug,
	_rasterizer_global_vertex_shader_decal,
	_rasterizer_global_vertex_shader_effect,
	_rasterizer_global_vertex_shader_particle_camera_facing,
	_rasterizer_global_vertex_shader_particle_direction_facing,
	_rasterizer_global_vertex_shader_particle_drawprim,
	_rasterizer_global_vertex_shader_particle_axis_aligned,
	_rasterizer_global_vertex_shader_dynamic_reflect_copy,
	_rasterizer_global_vertex_shader_lens_flare,
	_rasterizer_global_vertex_shader_fullscreen_quad = 12,
	_rasterizer_global_vertex_shader_screen,
	_rasterizer_global_vertex_shader_screen2,
	_rasterizer_global_vertex_shader_dynamic_screen,
	_rasterizer_global_vertex_shader_light_volume_fuzzy = 16,
	_rasterizer_global_vertex_shader_hud = 20,
	_rasterizer_global_vertex_shader_weather_plates,
	_rasterizer_global_vertex_shader_weather_particles,
	_rasterizer_global_vertex_shader_simple_shadow
};

/* How a shader is lit: the first word of its postprocess definition. */
enum
{
	_shader_lighting_model_accumulated_bump = 0,
	_shader_lighting_model_bump,
	_shader_lighting_model_no_bump = 4
};

/* Where the incident light of the indirect lightmap layer comes from. */
enum
{
	_shader_lightmap_type_texture = 0,
	_shader_lightmap_type_section_texture,
	_shader_lightmap_type_constant
};

/* ---------- forward declarations */

struct geometry_section;
struct geometry_section_info;
struct rasterizer_vertex_buffer;
struct s_shader_setup_data;
struct s_shader_setup_texture;
struct structure_lightmap_section;

/* ---------- prototypes */

void rasterizer_shader_set_render_state(long state, unsigned long value);
void rasterizer_submit_renderstate(unsigned long state, unsigned long value);
void rasterizer_submit_stipple(real stipple_value);
void rasterizer_submit_texture_stage_state(unsigned long texture_stage, unsigned long state, unsigned long value);
void rasterizer_submit_stream_and_declaration_flush(void);
void rasterizer_shader_override_texture_cached_state(long texture_stage_index, long bitmap_group_index, long bitmap_index);
void rasterizer_shader_set_default_texture(long texture_stage, long type, long usage);
void rasterizer_shader_set_texture(long texture_stage_index, s_shader_setup_texture const *setup_texture);
void rasterizer_shader_submit(s_shader_setup_data const *data);
void rasterizer_shader_submit_set_to_default_state(void);
void rasterizer_shader_program_frontend(long layer_index, long lighting_model, long lightmap_type, geometry_section_info const *section_info, geometry_section const *section, rasterizer_vertex_buffer const *skinned_position_buffer, structure_lightmap_section *lightmap_section);

#ifdef _XBOX
void rasterizer_shader_submit_initialize(void);
#else
inline void rasterizer_shader_submit_initialize(void)
{
}
#endif // _XBOX

#endif // __RASTERIZER_XBOX_SHADER_SUBMIT_H__
