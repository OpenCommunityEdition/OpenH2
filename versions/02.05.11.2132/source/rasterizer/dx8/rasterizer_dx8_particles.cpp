/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/particle_definitions.h"
#include "math/real_math.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "render/old_render_debug.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\dx8\\rasterizer_dx8_particles.cpp"

enum
{
	NUMBER_OF_VERTICES_PER_PARTICLE = 4,
	NUMBER_OF_PARTICLE_ROTATIONS = 16,

	VSH_CONSTANTS__PARTICLE_OFFSET = 25,
	VSH_CONSTANTS__PARTICLE_COUNT = 21
};

/* ---------- macros */

/* The corners of a particle go around it. */
#define PARTICLE_VERTEX_IS_RIGHT(vertex_index) (((vertex_index) ^ ((vertex_index) >> 1)) & 1)
#define PARTICLE_VERTEX_IS_BOTTOM(vertex_index) ((vertex_index) & 2)

#define PARTICLE_ROTATION(index) { sin((index) * (2.0f * _pi / (NUMBER_OF_PARTICLE_ROTATIONS - 1))), cos((index) * (2.0f * _pi / (NUMBER_OF_PARTICLE_ROTATIONS - 1))), 0.0f, 0.0f }

/* ---------- structures */

struct s_rasterizer_particle_globals
{
	bool inside_block;
};

/* _rasterizer_vertex_declaration_particle */
struct s_rasterizer_particle_vertex
{
	real_vector4d corner;
	real_vector3d direction;
	real frame_fade;
	real_point2d texture0;
	real_point3d center;
	real scale;
	real rotation;
	real_point2d texture1;
	unsigned long color;
};

/* ---------- globals */

static s_rasterizer_particle_globals rasterizer_particle_globals;

/* ---------- public code */

bool rasterizer_particle_group_begin(long billboard_type, long level_of_detail, long shader_index, long layer_index, long pass_index, real_matrix4x3 const *local_to_world_xform)
{
	match_assert(THIS_FILE, 34, rasterizer_particle_globals.inside_block==false);
	match_assert(THIS_FILE, 35, local_to_world_xform != NULL);

	c_particle_definition const *definition= (c_particle_definition const *)tag_get(PARTICLE_DEFINITION_TAG, shader_index);
	tag_block const *parameters= definition->get_shader_parameters();
	long shader_template_index= definition->get_shader_template_index();

	rasterizer_particle_globals.inside_block= true;

	/* the first bitmap of the shader */
	for (long parameter_index= 0; parameter_index < parameters->count; parameter_index++)
	{
		s_shader_parameter const *parameter= TAG_BLOCK_GET_ELEMENT(parameters, parameter_index, s_shader_parameter const);

		if (parameter->type == _shader_parameter_type_bitmap)
		{
			rasterizer_set_texture_direct(0, parameter->bitmap.index, 0, 0.0f);
			break;
		}
	}

	/* the blend mode of the first pass */
	{
		s_shader_template_definition const *shader_template= (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
		s_shader_template_global_lighting_model_reference const *lighting_model= TAG_BLOCK_GET_ELEMENT(&shader_template->global_lighting_models, 0, s_shader_template_global_lighting_model_reference const);
		s_shader_template_pass_reference const *pass_reference= TAG_BLOCK_GET_ELEMENT(&lighting_model->passes, 0, s_shader_template_pass_reference const);
		s_shader_pass_definition const *pass= (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);
		s_shader_pass_implementation const *implementation= TAG_BLOCK_GET_ELEMENT(&pass->implementations, 0, s_shader_pass_implementation const);

		if (implementation->state.alpha_blend_mode != _shader_state_alpha_blend_mode_custom)
		{
			switch (implementation->state.alpha_blend_mode)
			{
				case _shader_state_alpha_blend_mode_disabled:
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, false);
					break;
				case _shader_state_alpha_blend_mode_add:
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_ONE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
					break;
				case _shader_state_alpha_blend_mode_multiply:
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ZERO);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
					break;
				case _shader_state_alpha_blend_mode_add_source_times_destination_alpha:
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
					break;
				case _shader_state_alpha_blend_mode_add_source_times_source_alpha:
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
					break;
				case _shader_state_alpha_blend_mode_add_destination_times_inverse_source_alpha:
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_ONE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
					break;
				case _shader_state_alpha_blend_mode_alpha_blend:
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
					break;
				default:
					match_unreachable(THIS_FILE, 104);
			}
		}
		else
		{
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, false);
		}
	}

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, false);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

	switch (billboard_type)
	{
		case _rasterizer_particle_billboard_camera_facing:
			rasterizer_set_vertex_shader(_vertex_shader_particle_camera_facing);
			break;
		case _rasterizer_particle_billboard_direction_facing:
			rasterizer_set_vertex_shader(_vertex_shader_particle_direction_facing);
			break;
		case _rasterizer_particle_billboard_axis_aligned:
			rasterizer_set_vertex_shader(_vertex_shader_particle_axis_aligned);
			break;
		default:
			match_unreachable(THIS_FILE, 138);
			break;
	}

	{
		real_vector4d vsh_constants__inverse[VSH_CONSTANTS__INVERSE_COUNT]=
		{
			{ local_to_world_xform->forward.i, local_to_world_xform->left.i, local_to_world_xform->up.i, local_to_world_xform->position.x },
			{ local_to_world_xform->forward.j, local_to_world_xform->left.j, local_to_world_xform->up.j, local_to_world_xform->position.y },
			{ local_to_world_xform->forward.k, local_to_world_xform->left.k, local_to_world_xform->up.k, local_to_world_xform->position.z }
		};

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_OFFSET, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_COUNT);
	}

	{
		real_vector4d vsh_constants__particle[VSH_CONSTANTS__PARTICLE_COUNT]=
		{
			{ 26.0f, NUMBER_OF_PARTICLE_ROTATIONS - 1, 0.0f, 1.0f / (2.0f * _pi) },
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

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__PARTICLE_OFFSET, vsh_constants__particle, VSH_CONSTANTS__PARTICLE_COUNT);
	}

	return true;
}

void rasterizer_particle_group_add_screen_facing(real_point3d const *position, real scale, real rotation, unsigned long color, real_rectangle2d const *texture_bounds)
{
	OLD_render_debug_point(true, position, 0.5f, global_real_argb_cyan);
}

void rasterizer_particle_group_add_directed(real_point3d const *point, real_vector3d const *direction, real scale, real rotation, unsigned long color, real frame_fade, unsigned long flags, real_rectangle2d const *texture0_bounds, real_rectangle2d const *texture1_bounds, byte center_x, byte center_y)
{
	s_rasterizer_particle_vertex vertices[NUMBER_OF_VERTICES_PER_PARTICLE];

	for (long i= 0; i < NUMBER_OF_VERTICES_PER_PARTICLE; i++)
	{
		vertices[i].center= *point;
		vertices[i].direction= *direction;
		vertices[i].rotation= rotation;
		vertices[i].scale= scale;
		vertices[i].frame_fade= frame_fade;
		vertices[i].color= color;
		set_real_point2d(&vertices[i].texture0,
			PARTICLE_VERTEX_IS_RIGHT(i) ? texture0_bounds->x1 : texture0_bounds->x0,
			PARTICLE_VERTEX_IS_BOTTOM(i) ? texture0_bounds->y1 : texture0_bounds->y0);
		set_real_point2d(&vertices[i].texture1,
			PARTICLE_VERTEX_IS_RIGHT(i) ? texture1_bounds->x1 : texture1_bounds->x0,
			PARTICLE_VERTEX_IS_BOTTOM(i) ? texture1_bounds->y1 : texture1_bounds->y0);
		set_real_vector4d(&vertices[i].corner,
			PARTICLE_VERTEX_IS_RIGHT(i) ? 1.0 : -1.0,
			PARTICLE_VERTEX_IS_BOTTOM(i) ? 1.0 : -1.0,
			0.0f,
			1.0f);
	}

	rasterizer_dynamic_geometry_new(
		_rasterizer_dynamic_geometry_type_immediate,
		_rasterizer_dynamic_geometry_usage_raw_primitives,
		_rasterizer_dynamic_geometry_primitive_type_quad_list,
		_rasterizer_vertex_declaration_particle,
		NUMBER_OF_VERTICES_PER_PARTICLE,
		rasterizer_dynamic_geometry_build_vertices_default,
		0,
		NULL,
		vertices);
}

void rasterizer_particle_group_end(void)
{
	match_assert(THIS_FILE, 277, rasterizer_particle_globals.inside_block==true);
	rasterizer_particle_globals.inside_block= false;
}
