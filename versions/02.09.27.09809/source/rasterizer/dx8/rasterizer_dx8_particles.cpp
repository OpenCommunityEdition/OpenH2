/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "effects/particle_definitions.h"
#include "math/real_math.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "render/render_debug.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

#include <math.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\dx8\\rasterizer_dx8_particles.cpp"

enum
{
	VSH_CONSTANTS__PARTICLE_SYSTEM_OFFSET = 25,
	VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT = 21,

	PARTICLE_ROTATION_STEP_COUNT = 15,
	k_vertices_per_particle = 4
};

enum
{
	_particle_billboard_style_screen_facing = 0,
	_particle_billboard_style_parallel_to_direction,
	_particle_billboard_style_perpendicular_to_direction,
	_particle_billboard_style_vertical,
	_particle_billboard_style_horizontal
};

/* ---------- macros */

#define PARTICLE_ROTATION(step) \
	{ sin((step) * 2.0f * _pi / PARTICLE_ROTATION_STEP_COUNT), cos((step) * 2.0f * _pi / PARTICLE_ROTATION_STEP_COUNT), 0.0f, 0.0f }

#define PARTICLE_TEXCOORD(result, rectangle, u, v) \
	(result).i = (rectangle)->i + (rectangle)->k * u; \
	(result).j = (rectangle)->j + (rectangle)->l * v; \
	(result).k = 0.0f; \
	(result).l = 1.0f

#define PARTICLE_VERTEX(index, u, v) \
	vertices[index].position = *position; \
	vertices[index].direction = particles_face_up ? *global_up3d : *direction; \
	vertices[index].color = color; \
	vertices[index].scale = scale; \
	vertices[index].rotation = rotation; \
	vertices[index].frame_fade = frame_fade; \
	PARTICLE_TEXCOORD(vertices[index].primary_texcoord, primary_texcoords, u, v); \
	PARTICLE_TEXCOORD(vertices[index].secondary_texcoord, secondary_texcoords, u, v); \
	PARTICLE_TEXCOORD(vertices[index].corner_expand, corner_expand, u, v)

/* ---------- structures */

struct s_rasterizer_particle_globals
{
	bool inside_block;
};

struct s_particle_vertex
{
	real_vector4d corner_expand;
	real_vector3d direction;
	real frame_fade;
	real_vector4d primary_texcoord;
	real_point3d position;
	real scale;
	real rotation;
	real unused[4]; /* never written */
	real_vector4d secondary_texcoord;
	unsigned long color;
};

/* ---------- globals */

static s_rasterizer_particle_globals rasterizer_particle_globals = { false };

/* vertical and horizontal particles take the up vector for their direction */
static bool particles_face_up;

/* ---------- code */

bool rasterizer_particle_group_begin(
	long billboard_type,
	long level_of_detail,
	long shader_index,
	long layer_index,
	long pass_index,
	real_matrix4x3 const *local_to_world_xform)
{
	match_assert(THIS_FILE, 81, rasterizer_particle_globals.inside_block==false);
	match_assert(THIS_FILE, 82, local_to_world_xform != NULL);

	c_particle_definition const *definition = c_particle_definition::get(shader_index);
	tag_block const *shader_parameters = definition->get_shader_parameters();
	s_shader_parameter const *bitmap_parameter = NULL;

	for (long parameter_index = 0; parameter_index < shader_parameters->count; parameter_index++)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameters, parameter_index, s_shader_parameter);

		if (parameter->type == _shader_parameter_type_bitmap && parameter->bitmap.index != NONE)
		{
			bitmap_parameter = parameter;
			break;
		}
	}

	if (!bitmap_parameter)
	{
		return false;
	}

	rasterizer_set_texture_direct(0, bitmap_parameter->bitmap.index, 0, 0.0f);
	rasterizer_particle_globals.inside_block = true;

	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

	char const *shader_template_name = definition->get_shader_template_name();

	if (strstr(shader_template_name, "add"))
	{
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
	}
	else
	{
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
	}
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAFUNC, D3DCMP_GREATER);

	switch (billboard_type)
	{
	case _particle_billboard_style_screen_facing:
		rasterizer_set_vertex_shader(_vertex_shader_particle_camera_facing);
		particles_face_up = false;
		break;
	case _particle_billboard_style_parallel_to_direction:
		rasterizer_set_vertex_shader(_vertex_shader_particle_direction_facing);
		particles_face_up = false;
		break;
	case _particle_billboard_style_perpendicular_to_direction:
		rasterizer_set_vertex_shader(_vertex_shader_particle_axis_aligned);
		particles_face_up = false;
		break;
	case _particle_billboard_style_vertical:
		rasterizer_set_vertex_shader(_vertex_shader_particle_direction_facing);
		particles_face_up = true;
		break;
	case _particle_billboard_style_horizontal:
		rasterizer_set_vertex_shader(_vertex_shader_particle_axis_aligned);
		particles_face_up = true;
		break;
	default:
		match_vassert(THIS_FILE, 199, false, "unreachable");
		break;
	}

	{
		real_vector4d vsh_constants__inverse[VSH_CONSTANTS__INVERSE_COUNT] =
		{
			{ local_to_world_xform->forward.i, local_to_world_xform->left.i, local_to_world_xform->up.i, local_to_world_xform->position.x },
			{ local_to_world_xform->forward.j, local_to_world_xform->left.j, local_to_world_xform->up.j, local_to_world_xform->position.y },
			{ local_to_world_xform->forward.k, local_to_world_xform->left.k, local_to_world_xform->up.k, local_to_world_xform->position.z }
		};

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_OFFSET, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_COUNT);
	}

	rasterizer_upload_particle_system_constants();

	return true;
}

void rasterizer_particle_group_add_directionless(
	real_point3d const *position,
	real scale,
	real rotation,
	unsigned long color,
	real_rectangle2d const *texcoords)
{
	render_debug_point(true, position, 0.5f, global_real_argb_cyan);
}

void rasterizer_particle_group_setup(void)
{
}

void rasterizer_particle_group_add_directed(
	real_point3d const *position,
	real_vector3d const *direction,
	real scale,
	real rotation,
	unsigned long const color,
	real frame_fade,
	unsigned long flags,
	real_vector4d const *primary_texcoords,
	real_vector4d const *secondary_texcoords,
	real_vector4d const *corner_expand)
{
	static real const corners[k_vertices_per_particle][2] =
	{
		{ 0.0f, 0.0f },
		{ 1.0f, 0.0f },
		{ 1.0f, 1.0f },
		{ 0.0f, 1.0f }
	};
	s_particle_vertex vertices[k_vertices_per_particle];

	for (long index = 0; index < k_vertices_per_particle; index++)
	{
		vertices[index].position = *position;
		vertices[index].direction = particles_face_up ? *global_up3d : *direction;
		vertices[index].color = color;
		vertices[index].scale = scale;
		vertices[index].rotation = rotation;
		vertices[index].frame_fade = frame_fade;
		PARTICLE_TEXCOORD(vertices[index].primary_texcoord, primary_texcoords, corners[index][0], corners[index][1]);
		PARTICLE_TEXCOORD(vertices[index].secondary_texcoord, secondary_texcoords, corners[index][0], corners[index][1]);
		PARTICLE_TEXCOORD(vertices[index].corner_expand, corner_expand, corners[index][0], corners[index][1]);
	}

	rasterizer_dynamic_geometry_new(
		_rasterizer_dynamic_geometry_type_immediate,
		_rasterizer_dynamic_geometry_usage_raw_primitives,
		_rasterizer_dynamic_geometry_primitive_type_quad_list,
		_rasterizer_vertex_declaration_particle,
		sizeof(s_particle_vertex),
		k_vertices_per_particle,
		rasterizer_dynamic_geometry_build_vertices_default,
		0,
		NULL,
		vertices);
}

void rasterizer_particle_group_end(void)
{
	match_assert(THIS_FILE, 317, rasterizer_particle_globals.inside_block==true);
	rasterizer_particle_globals.inside_block = false;
}

void rasterizer_upload_particle_system_constants(void)
{
	real_vector4d vsh_constants[VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT] =
	{
		{ VSH_CONSTANTS__PARTICLE_SYSTEM_OFFSET + 1, PARTICLE_ROTATION_STEP_COUNT, 0.0f, 1.0f / (2.0f * _pi) },
		PARTICLE_ROTATION(0),
		PARTICLE_ROTATION(1),
		PARTICLE_ROTATION(2),
		PARTICLE_ROTATION(3),
		PARTICLE_ROTATION(4),
		PARTICLE_ROTATION(5),
		PARTICLE_ROTATION(6),
		PARTICLE_ROTATION(7),
		PARTICLE_ROTATION(8),
		PARTICLE_ROTATION(9),
		PARTICLE_ROTATION(10),
		PARTICLE_ROTATION(11),
		PARTICLE_ROTATION(12),
		PARTICLE_ROTATION(13),
		PARTICLE_ROTATION(14),
		PARTICLE_ROTATION(15),
		{ global_window_parameters.projection.view_to_world.forward.i, global_window_parameters.projection.view_to_world.left.i, global_window_parameters.projection.view_to_world.up.i, 0.0f },
		{ global_window_parameters.projection.view_to_world.forward.j, global_window_parameters.projection.view_to_world.left.j, global_window_parameters.projection.view_to_world.up.j, 0.0f },
		{ global_window_parameters.projection.view_to_world.forward.k, global_window_parameters.projection.view_to_world.left.k, global_window_parameters.projection.view_to_world.up.k, 0.0f },
		{ 1.0f, 0.0f, 0.99f, 42.0f }
	};

	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__PARTICLE_SYSTEM_OFFSET, vsh_constants, VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT);
}
