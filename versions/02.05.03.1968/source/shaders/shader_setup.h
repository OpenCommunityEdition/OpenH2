#ifndef __SHADER_SETUP_H__
#define __SHADER_SETUP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_shader_setup_maximum_vs_Vn_constants = 16,
	k_shader_setup_maximum_vs_Cn_constants = 192,
	k_shader_setup_maximum_vs_constants = 256,
	k_shader_setup_maximum_ps_constants = 18,
	k_shader_setup_maximum_textures = 4,
	k_shader_setup_maximum_override_states = 32
};

/* s_shader_setup_data.pixel_shader_type */
enum e_pixel_shader_type
{
	_pixel_shader_type_bump_lightmap = 0,
	_pixel_shader_type_reflection_cube_map,
	_pixel_shader_type_bump_cube_maps,
	_pixel_shader_type_texture_accumulate,
	_pixel_shader_type_environment_map,
	_pixel_shader_type_environment_map_bumped,
	_pixel_shader_type_light,
	_pixel_shader_type_light_utility,
	_pixel_shader_type_detail_textures,
	_pixel_shader_type_light_specular,
	_pixel_shader_type_light_diffuse,
	_pixel_shader_type_texture,
	_pixel_shader_type_self_illumination,

	/* pixel_shader_data has the whole shader. */
	_pixel_shader_type_data,

	NUMBER_OF_PIXEL_SHADER_TYPES
};

/* ---------- forward declarations */

struct XBOX_D3DPixelShaderDef;

/* ---------- types */

/* constant_index is an index into s_shader_setup_data.vs_constants. */
struct s_shader_setup_vs_Vn_constant
{
	long register_index;
	long constant_index;
};

struct s_shader_setup_vs_Cn_constant
{
	long register_index;
	long constant_index;
	long count;
};

struct s_shader_setup_ps_constant
{
	/* In bytes, from the start of the pixel shader. */
	word offset;

	word render_state;
	unsigned long value;
};

struct s_shader_setup_texture
{
	long bitmap_group_index;
	long bitmap_index;
	long texture_extern;
	real lod_bias;
};

struct s_shader_setup_state
{
	word state;

	/* NONE for a render state. */
	short texture_stage;

	unsigned long value;
};

struct s_shader_setup_data
{
	s_shader_setup_vs_Vn_constant vs_Vn_constants[k_shader_setup_maximum_vs_Vn_constants];
	s_shader_setup_vs_Cn_constant vs_Cn_constants[k_shader_setup_maximum_vs_Cn_constants];
	long vs_Vn_constant_count;
	long vs_Cn_constant_count;
	real_vector4d vs_constants[k_shader_setup_maximum_vs_constants];
	long pixel_shader_type;
	XBOX_D3DPixelShaderDef const *pixel_shader_data;
	s_shader_setup_ps_constant ps_constants[k_shader_setup_maximum_ps_constants];
	long ps_constant_count;
	s_shader_setup_texture textures[k_shader_setup_maximum_textures];
	long texture_count;
	s_shader_setup_state const *states;
	long state_count;
	s_shader_setup_state override_states[k_shader_setup_maximum_override_states];
	long override_state_count;
};

/* ---------- prototypes */

real shader_setup_compute_mipmap_lod(short bitmap_size, real texture_scale, real projected_size);
void shader_setup(long shader_index, long global_lighting_model_index, long layer_index, long pass_index, long implementation_index, real projected_size, s_shader_setup_data *result);
long shader_setup_get_global_lighting_model_index(long shader_index, long lighting_model_index);

#endif // __SHADER_SETUP_H__
