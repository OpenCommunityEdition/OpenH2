/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "geometry/geometry_definitions_new.h"
#include "models/render_model_definitions.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/dx8/rasterizer_dx8_models.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_models.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_models.h"
#include "render/render_lod.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\dx8\\rasterizer_dx8_models.cpp"

/* ---------- structures */

/* What rasterize_model_part gets in one long. */
struct s_model_part_reference
{
	unsigned long rendered_model_index : 12;
	unsigned long section_index : 10;
	unsigned long part_index : 6;
	unsigned long region_index : 4;
};

/* ---------- public code */

static void rasterizer_dx8_model_draw_part(render_model_definition const *definition, render_model_section const *section, long part_index)
{
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);

	if (geometry_part_type_is_opaque(part->type))
	{
		geometry_material const *material= TAG_BLOCK_GET_ELEMENT(&definition->materials, part->material_index, geometry_material);
		long diffuse_map_index= geometry_material_get_diffuse_map_index(material);
		bool success= true;

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, true));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CW));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, false));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, false));

		rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, diffuse_map_index, 0, 0.0f);
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

		rasterizer_set_texture(1, _bitmap_type_2d, _bitmap_usage_detail, NONE, 0, 0.0f);
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

		rasterizer_set_vertex_shader(_vertex_shader_model_fakelight);

		{
			real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4]=
			{
				{ 1.0f, 1.0f, 1.0f, 1.0f },
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f }
			};

			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT));
		}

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

		match_assert(THIS_FILE, 110, section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].hardware_format);
		match_assert(THIS_FILE, 111, section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_texcoord].hardware_format);
		match_assert(THIS_FILE, 112, section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space].hardware_format);
		match_assert(THIS_FILE, 113, section_data->runtime_dx8_index_buffer);
		match_assert(THIS_FILE, 115, section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].count == section->section_info.opaque_vertex_count_OLD);
		match_assert(THIS_FILE, 116, section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_texcoord].count == section->section_info.opaque_vertex_count_OLD);
		match_assert(THIS_FILE, 117, section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space].count == section->section_info.opaque_vertex_count_OLD);

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, _rasterizer_vertex_stream_position, (IDirect3DVertexBuffer8 *)section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].hardware_format, rasterizer_vertex_buffer_get_stride(&section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position])));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, _rasterizer_vertex_stream_texcoord, (IDirect3DVertexBuffer8 *)section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_texcoord].hardware_format, rasterizer_vertex_buffer_get_stride(&section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_texcoord])));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, _rasterizer_vertex_stream_tangent_space, (IDirect3DVertexBuffer8 *)section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space].hardware_format, rasterizer_vertex_buffer_get_stride(&section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space])));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8 *)section_data->runtime_dx8_index_buffer, 0));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLESTRIP, 0, section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].count, part->strip_start_index, part->indices_length - 2));

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_dx8_model_draw_part failed");
		}
	}
}

void rasterizer_dx8_model_simple_lighting_begin(void)
{
}

void rasterizer_dx8_model_simple_lighting_section_draw(void)
{
	if (rasterizer_debug_options.models)
	{
		render_model_definition const *definition= render_model_definition_get(global_rasterizer_state.model->render_model_index);
		render_model_section const *section= global_rasterizer_state.model_section;
		long part_index;

		match_assert(THIS_FILE, 222, section);

		for (part_index= 0; part_index < section->section_info.total_part_count; part_index++)
		{
			rasterizer_dx8_model_draw_part(definition, section, part_index);
		}
	}
}

void rasterizer_dx8_model_simple_lighting_end(void)
{
}

void rasterize_model_part(long shader_index, long scene_type, long level_of_detail, long layer_index, long pass_index, long part_reference)
{
	s_model_part_reference packed= *(s_model_part_reference *)&part_reference;
	s_rasterizer_model *model= rendered_model_get_rasterizer_model(packed.rendered_model_index);
	render_model_definition const *definition= render_model_definition_get(model->render_model_index);
	render_model_section const *section= TAG_BLOCK_GET_ELEMENT(&definition->sections, packed.section_index, render_model_section);
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, packed.part_index, geometry_part);

	if (geometry_part_type_is_opaque(part->type) && pass_index == 0)
	{
		global_rasterizer_state.pass_index= layer_index;
		global_rasterizer_state.model= model;
		global_rasterizer_state.model_region_index= packed.region_index;
		global_rasterizer_state.model_skinning= rasterizer_model_get_skinning(model);
		global_rasterizer_state.model_section= section;
		global_rasterizer_state.model_section_index= packed.section_index;

		rasterizer_set_model_skinning(packed.region_index);
		rasterizer_dx8_model_draw_part(definition, section, packed.part_index);

		global_rasterizer_state.model= NULL;
		global_rasterizer_state.pass_index= 0;
		global_rasterizer_state.model_region_index= NONE;
		global_rasterizer_state.model_skinning= NULL;
		global_rasterizer_state.model_section= NULL;
		global_rasterizer_state.model_section_index= NONE;
	}
}
