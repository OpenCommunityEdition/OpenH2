#ifndef __RASTERIZER_XBOX_SHADER_SUBMIT_H__
#define __RASTERIZER_XBOX_SHADER_SUBMIT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* indices into the global_vertex_shaders of the rasterizer globals */
enum e_rasterizer_global_vertex_shader
{
	_rasterizer_global_vertex_shader_convolution = 1,
	_rasterizer_global_vertex_shader_debug,
	_rasterizer_global_vertex_shader_decal,
	_rasterizer_global_vertex_shader_effect,
	_rasterizer_global_vertex_shader_dynamic_reflect_copy = 9,
	_rasterizer_global_vertex_shader_lens_flare,
	_rasterizer_global_vertex_shader_screen = 12,
	_rasterizer_global_vertex_shader_screen2,
	_rasterizer_global_vertex_shader_dynamic_screen,
	_rasterizer_global_vertex_shader_light_volume_fuzzy = 16,
	_rasterizer_global_vertex_shader_hud = 20,
	_rasterizer_global_vertex_shader_weather_plates,
	_rasterizer_global_vertex_shader_weather_particles,
	_rasterizer_global_vertex_shader_simple_shadow
};

/* ---------- prototypes */

#ifdef _XBOX
void rasterizer_shader_submit_initialize(void);
void rasterizer_submit_renderstate(unsigned long state, unsigned long value);
unsigned long rasterizer_submit_global_vertex_shader(long global_vertex_shader_index);
unsigned long rasterizer_submit_global_vertex_shader(long global_vertex_shader_index, long geometry_classification, long max_nodes_per_vertex);
void rasterizer_submit_stream_and_declaration_flush(void);
void rasterizer_submit_stipple(real stipple_value);
#else
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#endif
void rasterizer_submit_texture_stage_state(unsigned long texture_stage, unsigned long state, unsigned long value);
void rasterizer_synchronize_textures_force_submit(void);

#endif // __RASTERIZER_XBOX_SHADER_SUBMIT_H__
