/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/editor_stubs.h"
#include "geometry/geometry_definitions_new.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/dx8/rasterizer_dx8_stencilshadow_environment.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_environment.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render_structure.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"

/* ---------- code */

static void environment_begin_pass(void)
{
	bool success = true;

	rasterizer_set_vertex_shader(_vertex_shader_environment_fakelight);

	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CW));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL));

	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE2X));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_MODULATE2X));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLORARG1, D3DTA_TEXTURE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLORARG2, D3DTA_CURRENT));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAARG1, D3DTA_CURRENT));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_COLOROP, D3DTOP_DISABLE));
}

static bool environment_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	bool success = true;

	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, _rasterizer_vertex_stream_position, (IDirect3DVertexBuffer8 *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].hardware_format, rasterizer_vertex_buffer_get_stride(&cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position])));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, _rasterizer_vertex_stream_texcoord, (IDirect3DVertexBuffer8 *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_texcoord].hardware_format, rasterizer_vertex_buffer_get_stride(&cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_texcoord])));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, _rasterizer_vertex_stream_tangent_space, (IDirect3DVertexBuffer8 *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space].hardware_format, rasterizer_vertex_buffer_get_stride(&cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space])));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8 *)cluster_data->runtime_dx8_index_buffer, 0));

	{
		real cluster_color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

		editor_get_cluster_color(cluster, (real_rgb_color *)cluster_color);
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, 14, cluster_color, 1));
	}

	return success;
}

static bool environment_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *material)
{
	bool visible = false;

	if (!geometry_part_type_is_shadow_only(material->type) && !geometry_part_type_is_transparent(material->type))
	{
		bool success = true;
		structure_bsp const *structure = global_structure_bsp_get();
		long diffuse_map_index = geometry_material_get_diffuse_map_index(TAG_BLOCK_GET_ELEMENT(&structure->materials, material->material_index, geometry_material));

		rasterizer_set_texture(0, 0, 1, diffuse_map_index, 0, 0.0f);
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

		rasterizer_set_texture(1, 0, 2, NONE, 0, 0.0f);
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

		{
			real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
			{
				{ 1.0f, 1.0f, 1.0f, 1.0f },
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f }
			};

			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT));
		}

		visible = true;
	}

	return visible;
}

static void environment_draw_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *material, long strip_index_count, unsigned short const *strip_indices, long triangle_count)
{
	bool success = true;

	RASTERIZER_DX8_CALL(IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLESTRIP, 0, cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].count, material->strip_start_index, material->indices_length - 2));
}

void rasterizer_dx8_draw_environment_simple_lighting(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_begin_pass, environment_begin_cluster, environment_begin_material, environment_draw_material, NULL, NULL, NULL);
}

void rasterize_environment_strip(long shader_index, long scene_type, long level_of_detail, long layer_index, long pass_index, long strip_reference)
{
	s_render_structure_material_strip const *strip = (s_render_structure_material_strip const *)strip_reference;
	structure_bsp const *structure = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, strip->cluster_index, structure_cluster);
	structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
	geometry_part const *material = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, strip->part_index, geometry_part);

	if (!geometry_part_type_is_shadow_only(material->type) && !geometry_part_type_is_transparent(material->type) && pass_index == 0)
	{
		global_rasterizer_state.model = NULL;
		rasterizer_set_vertex_shader(_vertex_shader_environment_fakelight);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);

		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLORARG2, D3DTA_CURRENT);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_COLOROP, D3DTOP_DISABLE);

		IDirect3DDevice8_SetStreamSource(global_d3d_device, _rasterizer_vertex_stream_position, (IDirect3DVertexBuffer8 *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].hardware_format, rasterizer_vertex_buffer_get_stride(&cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position]));
		IDirect3DDevice8_SetStreamSource(global_d3d_device, _rasterizer_vertex_stream_texcoord, (IDirect3DVertexBuffer8 *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_texcoord].hardware_format, rasterizer_vertex_buffer_get_stride(&cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_texcoord]));
		IDirect3DDevice8_SetStreamSource(global_d3d_device, _rasterizer_vertex_stream_tangent_space, (IDirect3DVertexBuffer8 *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space].hardware_format, rasterizer_vertex_buffer_get_stride(&cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space]));
		IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8 *)cluster_data->runtime_dx8_index_buffer, 0);

		{
			real cluster_color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

			editor_get_cluster_color(cluster, (real_rgb_color *)cluster_color);
			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, 14, cluster_color, 1);
		}

		{
			structure_bsp const *structure = global_structure_bsp_get();
			long diffuse_map_index = geometry_material_get_diffuse_map_index(TAG_BLOCK_GET_ELEMENT(&structure->materials, material->material_index, geometry_material));

			rasterizer_set_texture(0, 0, 1, diffuse_map_index, 0, 0.0f);
		}

		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		rasterizer_set_texture(1, 0, 2, NONE, 0, 0.0f);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		{
			real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
			{
				{ 1.0f, 1.0f, 1.0f, 1.0f },
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
		}

		IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLESTRIP, 0, cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].count, material->strip_start_index, material->indices_length - 2);
	}
}
