/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "rasterizer/xbox/rasterizer_xbox_pushbuffer.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render_layers.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_particles.cpp"

#define VSH_CONSTANTS__PARTICLE_SYSTEM_START_INDEX 52
#define VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT 22

#define PARTICLE_ROTATION_STEP_COUNT 15

/* What the vertex attributes of a particle hold. */
enum
{
	_particle_vertex_attribute_direction = _rasterizer_vertex_attribute_node_indices,
	_particle_vertex_attribute_frame_fade = _rasterizer_vertex_attribute_node_weights,
	_particle_vertex_attribute_primary_texcoord = _rasterizer_vertex_attribute_texcoord,
	_particle_vertex_attribute_center = _rasterizer_vertex_attribute_binormal,
	_particle_vertex_attribute_scale_and_rotation = _rasterizer_vertex_attribute_tangent,
	_particle_vertex_attribute_corner_expand = _rasterizer_vertex_attribute_anisotropic_binormal,
	_particle_vertex_attribute_secondary_texcoord = _rasterizer_vertex_attribute_secondary_texcoord,
	_particle_vertex_attribute_color = _rasterizer_vertex_attribute_color
};

/* ---------- macros */

#define PARTICLE_ROTATION(step) \
	{ sin((step) * 2.0f * _pi / PARTICLE_ROTATION_STEP_COUNT), cos((step) * 2.0f * _pi / PARTICLE_ROTATION_STEP_COUNT), 0.0f, 0.0f }

/* ---------- structures */

struct s_rasterizer_particle_globals
{
	bool inside_block;

	/* nothing uses these */
	long unknown4; /* 0x4 */
	long unknown8; /* 0x8 */
};

/* ---------- globals */

static s_rasterizer_particle_globals rasterizer_particle_globals= { false, NONE, 0 };

bool g_pushing_vertices= true;
bool g_pushing_with_drawprim= true;

long k_direction_register= NONE;
long k_frame_fade_register= NONE;
long k_primary_texcoord_register= NONE;
long k_center_register= NONE;
long k_scale_and_rotation_register= NONE;
long k_corner_expand_register= NONE;
long k_secondary_texcoord_register= NONE;
long k_color_register= NONE;

/* ---------- public code */

void rasterizer_upload_particle_system_constants(void)
{
	if (rasterizer_globals.particle_constants_dirty)
	{
		real_vector4d vsh_constants[VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT]=
		{
			{ VSH_CONSTANTS__PARTICLE_SYSTEM_START_INDEX + 1, PARTICLE_ROTATION_STEP_COUNT, 0.0f, 1.0f / (2.0f * _pi) },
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
			{ 1.0f, 0.0f, 0.99f, 42.0f },
			{ 2.0f, 1.0f / 32767.0f, 1.0f, 42.0f }
		};
		long rotation_index;

		for (rotation_index= 1; rotation_index < PARTICLE_ROTATION_STEP_COUNT + 2; rotation_index++)
		{
			long next_rotation_index= rotation_index == PARTICLE_ROTATION_STEP_COUNT + 1 ? 1 : rotation_index + 1;

			vsh_constants[rotation_index].k= vsh_constants[next_rotation_index].i - vsh_constants[rotation_index].i;
			vsh_constants[rotation_index].l= vsh_constants[next_rotation_index].j - vsh_constants[rotation_index].j;
		}

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__PARTICLE_SYSTEM_START_INDEX, vsh_constants, VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT);
		rasterizer_globals.particle_constants_dirty= false;
	}
}

bool rasterizer_particle_group_begin(
	long billboard_type,
	long level_of_detail,
	long shader_index,
	long layer_index,
	long pass_index,
	real_matrix4x3 const *local_to_world_xform)
{
	match_assert(THIS_FILE, 115, local_to_world_xform != NULL);

	bool success= true;
	s_shader_pass_postprocess_implementation_new const *pass_implementation= shader_get_pass_implementation(shader_index, 0, layer_index, pass_index, 0);

	match_assert(THIS_FILE, 120, rasterizer_particle_globals.inside_block==false);
	rasterizer_particle_globals.inside_block= true;

	rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);

	{
		real_vector4d vsh_constants__inverse[VSH_CONSTANTS__INVERSE_XFORM_COUNT]=
		{
			{ local_to_world_xform->forward.i, local_to_world_xform->left.i, local_to_world_xform->up.i, local_to_world_xform->position.x },
			{ local_to_world_xform->forward.j, local_to_world_xform->left.j, local_to_world_xform->up.j, local_to_world_xform->position.y },
			{ local_to_world_xform->forward.k, local_to_world_xform->left.k, local_to_world_xform->up.k, local_to_world_xform->position.z }
		};
		HRESULT hr;

		DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_XFORM_START_INDEX, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_XFORM_COUNT)", 151);
		hr= IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_XFORM_START_INDEX, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_XFORM_COUNT);
		xbox_memory_consumer_end();
		success= success && SUCCEEDED(hr);
		if (!success)
		{
			rasterizer_error(hr, "IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_XFORM_START_INDEX, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_XFORM_COUNT)");
		}
	}

	rasterizer_shader_submit(shader_index, 0, layer_index, pass_index, 0, 10000.0f);

	{
		long render_layer= global_rasterizer_state.current_render_layer;

		global_rasterizer_state.current_render_layer= _render_layer_transparent;
		rasterizer_solid_color_conspiracy();
		global_rasterizer_state.current_render_layer= render_layer;
	}

	rasterizer_synchronize_textures();

	success= success && rasterizer_vertex_shader_classification_exists(pass_implementation->vertex_shader_index, _vertex_shader_class_particle + billboard_type);
	if (success)
	{
		rasterizer_submit_vertex_shader(pass_implementation->vertex_shader_index, _vertex_shader_class_particle + billboard_type);
		if (g_pushing_vertices && g_pushing_with_drawprim)
		{
			rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_particle_drawprim);
		}
		else
		{
			rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_particle);
		}
		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_upload_particle_system_constants();
		rasterizer_particle_group_setup();
	}

	return success;
}

void rasterizer_particle_group_add_directionless(
	real_point3d const *position,
	real scale,
	real rotation,
	unsigned long color,
	real_rectangle2d const *texcoords)
{
}

void rasterizer_particle_group_setup(void)
{
	k_direction_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_direction);
	k_frame_fade_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_frame_fade);
	k_primary_texcoord_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_primary_texcoord);
	k_center_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_center) - 1;
	k_scale_and_rotation_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_scale_and_rotation) - 1;
	k_corner_expand_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_corner_expand) - 1;
	k_secondary_texcoord_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_secondary_texcoord) - 1;
	k_color_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_color) - 1;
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
	if (g_pushing_vertices)
	{
		s_pushbuffer_handle handle;

		if (rasterizer_acquire_pushbuffer_handle(&handle,
			rasterizer_set_vertex_data_color_size() +
			2 * rasterizer_set_vertex_data_2f_size() +
			5 * rasterizer_set_vertex_data_4f_size() +
			rasterizer_draw_prim_up_header_size() +
			rasterizer_draw_prim_up_footer_size() + 8))
		{
			rasterizer_set_vertex_data_4f(&handle, k_direction_register, direction->i, direction->j, direction->k, 1.0f);
			rasterizer_set_vertex_data_2f(&handle, k_frame_fade_register, frame_fade, 0.0f);
			rasterizer_set_vertex_data_4f(&handle, k_center_register, position->x, position->y, position->z, 1.0f);
			rasterizer_set_vertex_data_2f(&handle, k_scale_and_rotation_register, scale, rotation);
			rasterizer_set_vertex_data_color(&handle, k_color_register, &color);
			rasterizer_set_vertex_data_4f(&handle, k_primary_texcoord_register, primary_texcoords->i, primary_texcoords->j, primary_texcoords->k, primary_texcoords->l);
			rasterizer_set_vertex_data_4f(&handle, k_corner_expand_register, corner_expand->i, corner_expand->j, corner_expand->k, corner_expand->l);
			rasterizer_set_vertex_data_4f(&handle, k_secondary_texcoord_register, secondary_texcoords->i, secondary_texcoords->j, secondary_texcoords->k, secondary_texcoords->l);

			rasterizer_draw_prim_up_header(&handle, D3DPT_QUADLIST, 8);
			*handle.data_pointer++= 0;
			*handle.data_pointer++= 0;
			*handle.data_pointer++= 1;
			*handle.data_pointer++= 0;
			*handle.data_pointer++= 0x00010001;
			*handle.data_pointer++= 0;
			*handle.data_pointer++= 0x00010000;
			*handle.data_pointer++= 0;
			rasterizer_draw_prim_up_footer(&handle);

			rasterizer_release_pushbuffer_handle(&handle);
		}
	}
	else
	{
		match_vassert(THIS_FILE, 276, false, "anyone using this? (rasterizer_particle_group_add_directed, g_pushing_vertices=false");
	}
}

void rasterizer_particle_group_end(void)
{
	match_assert(THIS_FILE, 326, rasterizer_particle_globals.inside_block==true);
	rasterizer_particle_globals.inside_block= false;
}
