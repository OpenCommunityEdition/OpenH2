#ifndef __RASTERIZER_DX8_VERTEX_SHADERS_H__
#define __RASTERIZER_DX8_VERTEX_SHADERS_H__
#pragma once

/* ---------- constants */

enum // vertex shaders
{
	/*000*/_vertex_shader_debug,
	/*001*/_vertex_shader_environment_fakelight,
	/*002*/_vertex_shader_model_fakelight,
	/*003*/_vertex_shader_screen,
	/*004*/_vertex_shader_effect,
	/*005*/_vertex_shader_particle_camera_facing,
	/*006*/_vertex_shader_particle_drawprim,
	/*007*/_vertex_shader_particle_direction_facing,
	/*008*/_vertex_shader_particle_axis_aligned,
	NUMBER_OF_VERTEX_SHADERS
};

/* ---------- types */

struct vertex_shader_desc
{
	unsigned long const *declaration;
	unsigned long const *code;
	unsigned long handle;
	unsigned long size;
	unsigned long vertex_declaration_index;
};

/* ---------- globals */

extern vertex_shader_desc vertex_shader_table[NUMBER_OF_VERTEX_SHADERS];

#endif // __RASTERIZER_DX8_VERTEX_SHADERS_H__
