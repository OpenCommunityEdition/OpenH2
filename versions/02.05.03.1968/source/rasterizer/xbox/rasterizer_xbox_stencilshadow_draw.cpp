/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_primitive.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_compute.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "render/render_structure.h"
#include "render/render_submit.h"
#include "structures/structure_bsp_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_stencilshadow_draw.cpp"

enum
{
	_rasterizer_vertex_register_isq_select = 11,

	k_maximum_stitch_vertex_count = 0x3FFF8,
	k_maximum_shadow_cluster_count = 512,
	k_maximum_shared_edge_count = 0x4000
};

/* ---------- prototypes */

static void rasterizer_stencilshadow_draw_caps(word const *front_indices, word front_index_count, word const *back_indices, word back_index_count, bool flip_back_faces);
static void rasterizer_stencilshadow_draw_stitches(word const *front_indices, word front_index_count, word const *back_indices, word back_index_count);

/* ---------- globals */

/* a byte for every vertex of the stitches, which are quads: whether it is one of the extruded ones */
static D3DVertexBuffer stitch_static_vertex_buffer;

/* ---------- public code */

void rasterizer_xbox_stencilshadow_draw_initialize(void)
{
	byte *static_data = NULL;
	long size = k_maximum_stitch_vertex_count;
	long vertex_index;

	size = physical_memory_round_up_allocation_size(size);
	static_data = (byte *)_physical_memory_malloc(_memory_stage_game_initialize, "stencil-static", size, FLAG(_physical_memory_write_combine_bit), THIS_FILE, 56);
	match_assert(THIS_FILE, 57, static_data);

	for (vertex_index = 0; vertex_index < size; vertex_index++)
	{
		static_data[vertex_index] = (vertex_index & 1) ? 255 : 0;
	}

	stitch_static_vertex_buffer.Common = D3DCOMMON_TYPE_VERTEXBUFFER | 1;
	stitch_static_vertex_buffer.Data = (DWORD)static_data;
	stitch_static_vertex_buffer.D3DResource::Lock = 0;
	IDirect3DVertexBuffer8_Register(&stitch_static_vertex_buffer, NULL);
}

bool rasterizer_render_model_draw_shadow_caps(word *front_indices, word front_index_count, word *back_indices, word back_index_count, render_model_section const *section, void const *skinned_vertices)
{
	render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);
	bool success = true;

	if (front_index_count || back_index_count)
	{
		rasterizer_vertex_declaration const *declaration = NULL;

		if (global_rasterizer_state.light.type == _light_type_projective || global_rasterizer_state.light.type == _light_type_orthogonal)
		{
			switch (section->section_info.geometry_classification_OLD)
			{
			case _geometry_classification_world:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_caps_projected_worldspace);
				break;
			case _geometry_classification_rigid:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_caps_projected_rigid);
				break;
			case _geometry_classification_rigid_boned:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_caps_projected_rigid_boned);
				break;
			case _geometry_classification_skinned:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_caps_projected_worldspace);
				break;
			}
		}
		else
		{
			switch (section->section_info.geometry_classification_OLD)
			{
			case _geometry_classification_world:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_caps_worldspace);
				break;
			case _geometry_classification_rigid:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_caps_rigid);
				break;
			case _geometry_classification_rigid_boned:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_caps_rigid_boned);
				break;
			case _geometry_classification_skinned:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_caps_worldspace);
				break;
			}
		}

		switch (section->section_info.geometry_classification_OLD)
		{
		case _geometry_classification_world:
			declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_rigid);
			break;
		case _geometry_classification_rigid:
			declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_rigid);
			break;
		case _geometry_classification_rigid_boned:
			declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_skinned_1_node);
			break;
		case _geometry_classification_skinned:
			declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_rigid);
			break;
		}

		if (section->section_info.geometry_classification_OLD == _geometry_classification_skinned)
		{
			rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)skinned_vertices, 12, 12, declaration);
		}
		else
		{
			long stride;

			switch (section->section_info.geometry_classification_OLD)
			{
			case _geometry_classification_world:
				stride = 12;
				break;
			case _geometry_classification_rigid:
				stride = 12;
				break;
			case _geometry_classification_rigid_boned:
				stride = 16;
				break;
			}

			rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].hardware_format, stride, stride, declaration);
		}
		rasterizer_submit_stream_and_declaration_flush();
	}

	rasterizer_stencilshadow_draw_caps(front_indices, front_index_count, back_indices, back_index_count, false);

	match_assert(THIS_FILE, 158, success);

	return success;
}

bool rasterizer_render_model_draw_stitches(word *indices, word index_count, render_model_section const *section, void const *vertices, bool back)
{
	bool success = true;
	render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);

	if (index_count > 0)
	{
		rasterizer_vertex_declaration const *first_declaration = NULL;
		rasterizer_vertex_declaration const *secondary_declaration = NULL;
		long stride;

		if (global_rasterizer_state.light.type == _light_type_projective || global_rasterizer_state.light.type == _light_type_orthogonal)
		{
			switch (section->section_info.geometry_classification_OLD)
			{
			case _geometry_classification_world:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_stitches_projected_worldspace);
				break;
			case _geometry_classification_rigid:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_stitches_projected_rigid);
				break;
			case _geometry_classification_rigid_boned:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_stitches_projected_rigid_boned);
				break;
			case _geometry_classification_skinned:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_stitches_projected_worldspace);
				break;
			}
		}
		else
		{
			switch (section->section_info.geometry_classification_OLD)
			{
			case _geometry_classification_world:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_stitches_worldspace);
				break;
			case _geometry_classification_rigid:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_stitches_rigid);
				break;
			case _geometry_classification_rigid_boned:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_stitches_rigid_boned);
				break;
			case _geometry_classification_skinned:
				rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_stitches_worldspace);
				break;
			}
		}

		switch (section->section_info.geometry_classification_OLD)
		{
		case _geometry_classification_world:
			stride = 6;
			break;
		case _geometry_classification_rigid:
			stride = 6;
			break;
		case _geometry_classification_rigid_boned:
			stride = 8;
			break;
		case _geometry_classification_skinned:
			stride = 6;
			break;
		}

		switch (section->section_info.geometry_classification_OLD)
		{
		case _geometry_classification_world:
		case _geometry_classification_skinned:
			first_declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_rigid);
			secondary_declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_secondary_rigid);
			break;
		case _geometry_classification_rigid:
			first_declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_rigid);
			secondary_declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_secondary_rigid);
			break;
		case _geometry_classification_rigid_boned:
			first_declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_skinned_1_node);
			secondary_declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_secondary_skinned_1_node);
			break;
		}

		if (section->section_info.geometry_classification_OLD == _geometry_classification_skinned)
		{
			/* the caller has skinned the vertices */
		}
		else
		{
			vertices = section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].hardware_format;
		}

		rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)vertices, stride, stride * 2, first_declaration);
		rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)vertices, stride, stride, secondary_declaration);
		rasterizer_submit_stream_and_declaration(&stitch_static_vertex_buffer, 1, 0, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_secondary_isq_select));
		rasterizer_submit_stream_and_declaration_flush();

		if (back)
		{
			rasterizer_stencilshadow_draw_stitches(NULL, 0, indices, index_count);
		}
		else
		{
			rasterizer_stencilshadow_draw_stitches(indices, index_count, NULL, 0);
		}
	}

	return success;
}

static void rasterizer_stencilshadow_draw_caps(word const *front_indices, word front_index_count, word const *back_indices, word back_index_count, bool flip_back_faces)
{
	bool success = true;

	if (front_index_count)
	{
		RASTERIZER_XBOX_CALL(300, IDirect3DDevice8_SetVertexData4s( global_d3d_device, 11, 0, 0, 1, 0));

		if (stencilshadow_control.single_pass_vol)
		{
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_GREATEREQUAL);
			rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, front_indices, front_index_count, NONE);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_INCR);
			rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, front_indices, front_index_count, NONE);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_back);
			rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_DECR);
			rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, front_indices, front_index_count, NONE);

			render_submit_profile_increment(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_calls);
			render_submit_profile_increment(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_calls);
			render_submit_profile_add(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_indices, 2 * front_index_count);
		}
	}

	if (back_index_count)
	{
		RASTERIZER_XBOX_CALL(332, IDirect3DDevice8_SetVertexData4s( global_d3d_device, 11, 1, flip_back_faces?1:0, flip_back_faces?0:1, 0));

		if (stencilshadow_control.single_pass_vol)
		{
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_GREATEREQUAL);
			rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, back_indices, back_index_count, NONE);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, flip_back_faces ? D3DSTENCILOP_DECR : D3DSTENCILOP_INCR);
			rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, back_indices, back_index_count, NONE);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_back);
			rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, flip_back_faces ? D3DSTENCILOP_INCR : D3DSTENCILOP_DECR);
			rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, back_indices, back_index_count, NONE);

			render_submit_profile_increment(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_calls);
			render_submit_profile_increment(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_calls);
			render_submit_profile_add(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_indices, 2 * back_index_count);
		}
	}
}

bool rasterizer_cluster_draw_shadow_caps(structure_cluster const *cluster, structure_cluster_data const *cluster_data, word *indices, word index_count)
{
	bool success = true;
	word *front_strip;
	word front_strip_length;
	word *back_strip;
	word back_strip_length;

	if (stencilshadow_control.env_brev)
	{
		front_strip = indices;
		front_strip_length = index_count;
		back_strip = indices;
		back_strip_length = index_count;
	}
	else
	{
		match_vassert(THIS_FILE, 385, false, "it's bernie reverse or nuttin");
	}

	if (stencilshadow_control.debug_hulls)
	{
	}

	if (front_strip_length || back_strip_length)
	{
		long stride = rasterizer_vertex_buffer_get_stride(&cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position]);

		rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_caps_worldspace);
		rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].hardware_format, stride, stride, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_rigid));
		rasterizer_submit_stream_and_declaration_flush();
	}

	rasterizer_stencilshadow_draw_caps(front_strip, front_strip_length, back_strip, back_strip_length, true);

	match_assert(THIS_FILE, 416, success);

	return success;
}

bool rasterizer_cluster_draw_stitches(structure_cluster const *cluster, structure_cluster_data const *cluster_data, word *front_indices, word front_index_count, word *back_indices, word back_index_count)
{
	bool success = true;

	match_assert(THIS_FILE, 430, cluster);
	match_assert(THIS_FILE, 431, cluster_data);

	if (front_index_count + back_index_count > 0)
	{
		D3DVertexBuffer *vertex_buffer = (D3DVertexBuffer *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].hardware_format;
		long stride = 6;

		rasterizer_submit_vertex_shader_code(_vertex_shader_stencilshadow_stitches_worldspace);
		rasterizer_submit_stream_and_declaration(vertex_buffer, stride, stride * 2, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_rigid));
		rasterizer_submit_stream_and_declaration(vertex_buffer, stride, stride, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_secondary_rigid));
		rasterizer_submit_stream_and_declaration(&stitch_static_vertex_buffer, 1, 0, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_secondary_isq_select));
		rasterizer_submit_stream_and_declaration_flush();

		rasterizer_stencilshadow_draw_stitches(front_indices, front_index_count, back_indices, back_index_count);
	}

	return success;
}

static void rasterizer_stencilshadow_draw_stitches(word const *front_indices, word front_index_count, word const *back_indices, word back_index_count)
{
	if (MAX(front_index_count, back_index_count) > k_maximum_stitch_vertex_count)
	{
		match_vwarn(THIS_FILE, 485, false, "###WARN tried to draw too many stitch quads");
	}

	if (stencilshadow_control.single_pass_vol)
	{
		bool success = true;

		if (front_index_count)
		{
			RASTERIZER_XBOX_CALL(500, IDirect3DDevice8_SetVertexData4s( global_d3d_device, 11, 0, 1, 0, 0));
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESS);
			rasterizer_submit_indices(D3DPT_QUADLIST, front_indices, front_index_count, NONE);
		}

		if (back_index_count)
		{
			RASTERIZER_XBOX_CALL(514, IDirect3DDevice8_SetVertexData4s( global_d3d_device, 11, 0, 0, 1, 0));
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_GREATEREQUAL);
			rasterizer_submit_indices(D3DPT_QUADLIST, back_indices, back_index_count, NONE);
		}
	}
	else
	{
		if (front_index_count)
		{
			rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_DECR);
			rasterizer_submit_indices(D3DPT_QUADLIST, front_indices, front_index_count, NONE);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_back);
			rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
			rasterizer_submit_indices(D3DPT_QUADLIST, front_indices, front_index_count, NONE);

			render_submit_profile_increment(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_calls);
			render_submit_profile_increment(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_calls);
			render_submit_profile_add(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_indices, 2 * front_index_count);
		}

		if (back_index_count)
		{
			rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_INCR);
			rasterizer_submit_indices(D3DPT_QUADLIST, back_indices, back_index_count, NONE);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_back);
			rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_DECR);
			rasterizer_submit_indices(D3DPT_QUADLIST, back_indices, back_index_count, NONE);

			render_submit_profile_increment(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_calls);
			render_submit_profile_increment(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_calls);
			render_submit_profile_add(_render_submit_profile_type_lit, _render_submit_geometry_type_shadows, _render_submit_attribute_indices, 2 * back_index_count);
		}
	}
}

void rasterizer_draw_environment_shadows(void)
{
	long total_cluster_count;
	long visible_cluster_count;
	long cluster_first_subcluster_indices[k_maximum_shadow_cluster_count];
	unsigned long const *subcluster_rendered_bitvector;
	unsigned long const *subcluster_carmack_reverse_bitvector;

	match_assert(THIS_FILE, 569, global_rasterizer_state.environment_scene_type == _render_scene_type_shadow_casting);

	visible_cluster_count = render_structure_get_clusters(global_rasterizer_state.environment_scene_type, k_maximum_shadow_cluster_count, &total_cluster_count, cluster_first_subcluster_indices, &subcluster_rendered_bitvector, &subcluster_carmack_reverse_bitvector);
	if (visible_cluster_count > 0 && stencilshadow_control.shadow)
	{
		long shared_edge_count = 0;
		unsigned long shared_edge_visible_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_shared_edge_count)];
		unsigned long shared_edge_facing_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_shared_edge_count)];
		unsigned long shared_edge_carmack_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_shared_edge_count)];
		long shared_edge_offsets[k_maximum_shadow_cluster_count];
		long cluster_index;

		csmemset(shared_edge_offsets, NONE, sizeof(shared_edge_offsets));
		for (cluster_index = 0; cluster_index < total_cluster_count; cluster_index++)
		{
			long first_subcluster_index = cluster_first_subcluster_indices[cluster_index];

			if (first_subcluster_index != NONE)
			{
				rasterizer_stencilshadow_isq_cluster_shadow_draw(&global_rasterizer_state.light, cluster_index, cluster_first_subcluster_indices, subcluster_rendered_bitvector, subcluster_carmack_reverse_bitvector,
					&shared_edge_count, k_maximum_shared_edge_count, shared_edge_offsets, shared_edge_visible_bitvector, shared_edge_facing_bitvector, shared_edge_carmack_bitvector);
			}
		}
	}
}

void rasterizer_xbox_stencilshadow_set_shadow_pixel_shader(void)
{
	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSFinalCombinerConstant0 = 0x01000000;
	pixel_shader.definition.PSFinalCombinerConstant1 = 0xFF000000;
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
	rasterizer_submit_pixel_shader(&pixel_shader);
}

void rasterizer_xbox_stencilshadow_do_screenspace_effects(void)
{
	if (stencilshadow_control.stencil_mode == 2)
	{
		D3DSurface *back_buffer;

		IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &back_buffer);
		IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_ZBUFFER, 0, 0.0f, 0);
		IDirect3DDevice8_CopyRects(global_d3d_device, global_d3d_surface_b, NULL, 0, back_buffer, NULL);
		IDirect3DSurface8_Release(back_buffer);
	}

	if (stencilshadow_control.stencil_mode == 3)
	{
		bool success = true;
		struct pixel_shader shader;

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_clear(3, 0xFFFF00, 0.0f, 0);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);

		csmemset(&shader, 0, sizeof(shader));
		shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
		shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);

		rasterizer_submit_vertex_shader(_rasterizer_global_vertex_shader_screen2);

		{
			long viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			long viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real_vector2d screen_offset =
			{
				global_window_parameters.camera.viewport_bounds.x0 * 2.0f / viewport_width + 1.0f,
				global_window_parameters.camera.viewport_bounds.y0 * 2.0f / viewport_height + 1.0f
			};
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -screen_offset.i - 1.0f / viewport_width },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + screen_offset.j },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f }
			};
			real vsh_constants__texscale[1][4] =
			{
				{ 1.0f, 1.0f, 1.0f, 1.0f }
			};

			rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
			rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__SCREENPROJ_OFFSET + 4, vsh_constants__texscale, 1);
		}

		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFF);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);

		{
			short viewport_width = 640;
			short viewport_height = 480;
			real_argb_color const *colors[] =
			{
				global_real_argb_red,
				global_real_argb_green,
				global_real_argb_blue,
				global_real_argb_cyan,
				global_real_argb_magenta,
				global_real_argb_pink,
				global_real_argb_lightblue,
				global_real_argb_orange,
				global_real_argb_purple
			};
			long stencil_values[] = { 0x80, 0x81, 0x7F, 0x82, 0x7E, 0x83, 0x7D, 0x84, 0x7C };
			long number_of_colors = NUMBEROF(colors);
			long pass_index;

			for (pass_index = 0; pass_index < number_of_colors; pass_index++)
			{
				shader.definition.PSFinalCombinerConstant0 = real_argb_color_to_pixel32(colors[pass_index]);
				rasterizer_submit_pixel_shader(&shader);
				rasterizer_submit_renderstate(D3DRS_STENCILREF, stencil_values[pass_index]);
				rasterizer_synchronize_textures();

				RASTERIZER_XBOX_CALL(882, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(883, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
				RASTERIZER_XBOX_CALL(884, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, 0, 0));
				RASTERIZER_XBOX_CALL(885, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 640, 0));
				RASTERIZER_XBOX_CALL(886, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, viewport_width, 0));
				RASTERIZER_XBOX_CALL(887, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 640, 480));
				RASTERIZER_XBOX_CALL(888, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, viewport_width, viewport_height));
				RASTERIZER_XBOX_CALL(889, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 480));
				RASTERIZER_XBOX_CALL(890, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, 0, viewport_height));
				RASTERIZER_XBOX_CALL(891, IDirect3DDevice8_End(global_d3d_device));
			}
		}
	}

	IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_STENCIL, 0, 0.0f, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
}
