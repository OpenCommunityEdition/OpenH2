/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "decorators/decorator_definitions.h"
#include "decorators/decorators.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_types.h"
#include "rasterizer/xbox/rasterizer_xbox_decorators.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render.h"
#include "render/render_debug_commands.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_primitive.h"
#include "render/render_section_visibility.h"
#include "render/render_visible_geometry.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\dx8\\rasterizer_dx8_visible_section.cpp"

enum
{
	_geometry_part_no_strips_bit = 3
};

enum
{
	k_section_vertex_buffer_count = 3,
	k_decorator_placement_warning_interval = 5000
};

enum
{
	VSH_CONSTANTS__CLUSTER_COLOR_OFFSET = 8,
	VSH_CONSTANTS__CLUSTER_COLOR_COUNT = 1,
	VSH_CONSTANTS__SPRITE_UP_OFFSET = 80,
	VSH_CONSTANTS__SPRITE_LEFT_OFFSET = 81,
	VSH_CONSTANTS__SPRITE_FORWARD_OFFSET = 82
};

/* ---------- prototypes */

static void rasterizer_visible_section_cluster_color_begin(structure_cluster const *cluster);
static void rasterizer_visible_section_cluster_color_end(void);

/* ---------- public code */

bool rasterizer_visible_section_part_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	bool success;

	render_visible_geometry_get_section((short)(user_data >> 8));

	success = true;
	geometry->geometry_type = (byte)NONE;
	geometry->pass_implementation = NULL;
	geometry->extern_info = NULL;
	geometry->vertex_shader_class = 0;
	geometry->primary_sort_key = (word)NONE;
	geometry->secondary_sort_key = (unsigned long)NONE;

	if (layer_index != _render_layer_texaccum && layer_index != _render_layer_transparent)
	{
		success = !TEST_BIT(shader_get_available_layers(shader_index, 0), _render_layer_texaccum);
	}

	if (layer_index == _render_layer_overlay)
	{
		success = false;
	}

	return success;
}

void rasterizer_visible_section_part_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static bool warned_about_bitmap_format = false;
	bool success = true;
	long part_index = user_data & 0xFF;
	long visible_index = (user_data >> 8) & 0xFFFF;
	s_render_visible_section const *render_visible_section = render_visible_geometry_get_section((short)visible_index);
	geometry_section const *section = render_visible_geometry_get_geometry_section((short)visible_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part);
	long bitmap_group_index = NONE;
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	structure_cluster const *cluster;

	shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, _shader_property_type_diffuse_map, &bitmap_group_index);
	cluster = render_visible_section_is_structure((short)visible_index);
	if (cluster)
	{
		rasterizer_visible_section_cluster_color_begin(cluster);
	}

	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE), "global_d3d_device->SetRenderState( D3DRS_ZENABLE, D3DZB_TRUE)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, true), "global_d3d_device->SetRenderState( D3DRS_ZWRITEENABLE, true)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL), "global_d3d_device->SetRenderState( D3DRS_ZFUNC, D3DCMP_LESSEQUAL)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0), "global_d3d_device->SetRenderState( D3DRS_ZBIAS, 0)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CW), "global_d3d_device->SetRenderState( D3DRS_CULLMODE, D3DCULL_CW)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, false), "global_d3d_device->SetRenderState( D3DRS_ALPHABLENDENABLE, false)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, false), "global_d3d_device->SetRenderState( D3DRS_ALPHATESTENABLE, false)");

	if (!render_debug_no_sapien_textures)
	{
		if (bitmap_group_index != NONE)
		{
			bitmap_group const *group = bitmap_group_get(bitmap_group_index);

			if (group->bitmaps.count > 0)
			{
				bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);

				if (bitmap->format != _bitmap_format_r5g6b5 &&
					bitmap->format != _bitmap_format_a1r5g5b5 &&
					bitmap->format != _bitmap_format_a4r4g4b4 &&
					bitmap->format != _bitmap_format_x8r8g8b8 &&
					bitmap->format != _bitmap_format_a8r8g8b8 &&
					bitmap->format != _bitmap_format_dxt1 &&
					bitmap->format != _bitmap_format_dxt3 &&
					bitmap->format != _bitmap_format_dxt5 &&
					bitmap->format != _bitmap_format_y8)
				{
					if (!warned_about_bitmap_format)
					{
						error(_error_silent, "### WARNING shader \"%s\" has diffuse bitmap with an incompatible format (%s) - cannot render on the PC!!", tag_get_name(shader_index), bitmap_format_get_string(bitmap->format));
						warned_about_bitmap_format = true;
					}
					bitmap_group_index = NONE;
				}
			}
		}

		rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, 0, 0.0f);
		RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP), "global_d3d_device->SetTextureStageState( 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP)");
		RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP), "global_d3d_device->SetTextureStageState( 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP)");
		RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR), "global_d3d_device->SetTextureStageState( 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR)");
		RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR), "global_d3d_device->SetTextureStageState( 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR)");
		RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR), "global_d3d_device->SetTextureStageState( 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR)");
	}
	else
	{
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTexture(global_d3d_device, 0, (IDirect3DBaseTexture8*)NULL));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTexture(global_d3d_device, 1, (IDirect3DBaseTexture8*)NULL));
	}

	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE2X), "global_d3d_device->SetTextureStageState( 0, D3DTSS_COLOROP, D3DTOP_MODULATE2X)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE), "global_d3d_device->SetTextureStageState( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE), "global_d3d_device->SetTextureStageState( 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1), "global_d3d_device->SetTextureStageState( 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE), "global_d3d_device->SetTextureStageState( 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE), "global_d3d_device->SetTextureStageState( 1, D3DTSS_COLOROP, D3DTOP_DISABLE)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE), "global_d3d_device->SetTextureStageState( 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP), "global_d3d_device->SetTextureStageState( 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP), "global_d3d_device->SetTextureStageState( 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR), "global_d3d_device->SetTextureStageState( 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR), "global_d3d_device->SetTextureStageState( 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR)");
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR), "global_d3d_device->SetTextureStageState( 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR)");

	{
		bool instanced_geometry = TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit);

		if (render_visible_section->geometry_index != NONE)
		{
			match_assert(THIS_FILE, 232, !k_render_debug_lightmap_shadows || TEST_BIT(render_visible_section->flags,_render_visible_section_is_strip_bit));

			rasterizer_set_model_skinning_new(render_visible_section->skinning_memory_index, render_visible_section->region_index);
			rasterizer_set_vertex_shader(_vertex_shader_model_fakelight);
		}
		else
		{
			match_assert(THIS_FILE, 241, !k_render_debug_lightmap_shadows || !TEST_BIT(render_visible_section->flags,_render_visible_section_is_strip_bit));

			if (instanced_geometry)
			{
				real_matrix4x3 const *matrix = render_visible_section->world_transform;
				real skinning_matrix[3][4] =
				{
					{ matrix->forward.i, matrix->left.i, matrix->up.i, matrix->position.x },
					{ matrix->forward.j, matrix->left.j, matrix->up.j, matrix->position.y },
					{ matrix->forward.k, matrix->left.k, matrix->up.k, matrix->position.z }
				};

				RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__NODEMATRIX_OFFSET, &skinning_matrix, 3), "IDirect3DDevice8_SetVertexShaderConstant( global_d3d_device, VSH_CONSTANTS__NODEMATRIX_OFFSET, &skinning_matrix, 3)");
				rasterizer_set_vertex_shader(_vertex_shader_instanced_geometry_fakelight);
			}
			else
			{
				rasterizer_set_vertex_shader(_vertex_shader_environment_fakelight);
			}
		}

		{
			bool vertex_buffers_valid = true;
			long const stream_mapping[k_section_vertex_buffer_count] =
			{
				_rasterizer_vertex_stream_position,
				_rasterizer_vertex_stream_texcoord,
				_rasterizer_vertex_stream_tangent_space
			};
			long vertex_buffer_index;

			for (vertex_buffer_index = 0; vertex_buffer_index < k_section_vertex_buffer_count; vertex_buffer_index++)
			{
				rasterizer_vertex_buffer const *vb = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, vertex_buffer_index, rasterizer_vertex_buffer);

				/* the vertex shader of the models needs the node of every vertex */
				if (stream_mapping[vertex_buffer_index] == _rasterizer_vertex_stream_position && render_visible_section->geometry_index != NONE &&
					rasterizer_vertex_get_type_from_declaration_index(vb->type) != 5)
				{
					vertex_buffers_valid = false;
				}

				RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetStreamSource(global_d3d_device, stream_mapping[vertex_buffer_index], (IDirect3DVertexBuffer8 *)vb->hardware_format, vb->stride), "global_d3d_device->SetStreamSource(stream_mapping[vertex_buffer_index], (IDirect3DVertexBuffer8 *)vb->hardware_format, vb->stride)");
			}

			if (vertex_buffers_valid)
			{
				IDirect3DIndexBuffer8 *index_buffer = (IDirect3DIndexBuffer8 *)section->index_buffer;

				if (index_buffer)
				{
					bool is_strip;
					geometry_section_info const *section_info;

					RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetIndices(global_d3d_device, index_buffer, 0), "global_d3d_device->SetIndices( index_buffer, 0)");

					is_strip = TEST_BIT(render_visible_section->flags, _render_visible_section_is_strip_bit);
					is_strip = is_strip && !TEST_BIT(part->flags, _geometry_part_no_strips_bit);
					section_info = render_visible_geometry_get_geometry_section_info((short)visible_index, instanced_geometry);
					RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, is_strip ? D3DPT_TRIANGLESTRIP : D3DPT_TRIANGLELIST, 0, section_info->total_vertex_count, part->indices_start_index, is_strip ? part->indices_length - 2 : part->indices_length / 3), "global_d3d_device->DrawIndexedPrimitive( is_strip ? D3DPT_TRIANGLESTRIP : D3DPT_TRIANGLELIST, 0, section_info->total_vertex_count, part->indices_start_index, is_strip ? part->indices_length-2 : part->indices_length/3)");
				}
			}
		}
	}

	if (cluster)
	{
		rasterizer_visible_section_cluster_color_end();
	}
}

bool rasterizer_decorator_model_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	geometry->implementation_index = 0;
	geometry->geometry_type = _rendered_geometry_type_rigid;
	geometry->primary_sort_key = NONE;
	geometry->secondary_sort_key = user_data;
	geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index);
	geometry->extern_info = NULL;
	geometry->vertex_shader_class = 0;

	return true;
}

bool rasterizer_decorator_decal_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);

	if (group.vertex_count > 0)
	{
		geometry->implementation_index = 0;
		geometry->geometry_type = _rendered_geometry_type_decorator;
		geometry->primary_sort_key = NONE;
		geometry->secondary_sort_key = user_data;
		geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index);
		geometry->extern_info = NULL;
		geometry->vertex_shader_class = 0;

		return true;
	}

	return false;
}

bool rasterizer_decorator_sprite_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);

	if (group.vertex_count > 0)
	{
		geometry->implementation_index = 0;
		geometry->geometry_type = _rendered_geometry_type_decorator;
		geometry->primary_sort_key = NONE;
		geometry->secondary_sort_key = user_data;
		geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index);
		geometry->extern_info = NULL;
		geometry->vertex_shader_class = 0;

		return true;
	}

	return false;
}

/* blam.exe has this function here. Nothing calls it and no map names it: name and parameters are unknown. It stands between two inline functions of which
	only rasterizer_decorator_model_render has need (fast_normalize3d and set_real_vector4d), so it may be one as well. */
bool rasterizer_visible_section_unknown0(void)
{
	return false;
}

void rasterizer_decorator_decal_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static real block_areas[3] =
	{
		k_decorator_block_size * k_decorator_block_size,
		k_decorator_block_size * k_decorator_block_size * 2.0f,
		8.0f * k_decorator_block_size * k_decorator_block_size
	};
	static real block_area_fractions[3] =
	{
		k_decorator_block_size * k_decorator_block_size / 4.0f,
		k_decorator_block_size * k_decorator_block_size / 2.0f,
		k_decorator_block_size * k_decorator_block_size
	};
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);
	scenario *scenario = global_scenario_get();
	tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);
	c_decorator_class_definition const &decorator_class = decorator_set->get_class(group.class_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	long bitmap_group_index;

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CW);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 128);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_TEXTUREFACTOR, 0xFFFFFFFF);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
	shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, _shader_property_type_diffuse_map, &bitmap_group_index);
	rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, 0, 0.0f);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 1);

	{
		rasterizer_vertex_buffer const *vertex_buffer = cache_block.get_decal_vertex_buffer();

		rasterizer_set_vertex_shader(_vertex_shader_decorator_decal);
		IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, (IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format, vertex_buffer->stride);
	}

	switch (decorator_class.get_type())
	{
	case _decorator_type_floating_decal:
		IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8 *)cache_block.get_decal_triangle_buffer()->hardware_format, 0);
		IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, cache_block.get_decal_vertex_count(), group.first_index_index, group.index_count / 3);
		break;
	case _decorator_type_projected_decal:
		IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, group.first_vertex_index, group.vertex_count / 3);
		break;
	}

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
}

void rasterizer_decorator_screen_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static real block_areas[3] =
	{
		k_decorator_block_size * k_decorator_block_size,
		k_decorator_block_size * k_decorator_block_size * 2.0f,
		8.0f * k_decorator_block_size * k_decorator_block_size
	};
	static real block_area_fractions[3] =
	{
		k_decorator_block_size * k_decorator_block_size / 4.0f,
		k_decorator_block_size * k_decorator_block_size / 2.0f,
		k_decorator_block_size * k_decorator_block_size
	};
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	rasterizer_vertex_buffer const *vertex_buffer = cache_block.get_sprite_vertex_buffer();
	real_vector3d left;
	long bitmap_group_index;

	rasterizer_set_vertex_shader(_vertex_shader_decorator_screen_sprite);
	IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, (IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format, vertex_buffer->stride);
	IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8 *)cache_block.get_sprite_triangle_buffer()->hardware_format, 0);

	cross_product3d(&render.camera.up, &render.camera.forward, &left);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SPRITE_UP_OFFSET, &render.camera.up, 1);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SPRITE_LEFT_OFFSET, &left, 1);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SPRITE_FORWARD_OFFSET, &render.camera.forward, 1);

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 128);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, FALSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, _shader_property_type_diffuse_map, &bitmap_group_index);
	rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, 0, 0.0f);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 1);
	IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, cache_block.get_sprite_vertex_count(), group.first_index_index, group.index_count / 3);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
}

void rasterizer_decorator_axis_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static real block_areas[3] =
	{
		k_decorator_block_size * k_decorator_block_size,
		k_decorator_block_size * k_decorator_block_size * 2.0f,
		8.0f * k_decorator_block_size * k_decorator_block_size
	};
	static real block_area_fractions[3] =
	{
		k_decorator_block_size * k_decorator_block_size / 4.0f,
		k_decorator_block_size * k_decorator_block_size / 2.0f,
		k_decorator_block_size * k_decorator_block_size
	};
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	rasterizer_vertex_buffer const *vertex_buffer = cache_block.get_sprite_vertex_buffer();
	real_vector3d left;
	long bitmap_group_index;

	rasterizer_set_vertex_shader(_vertex_shader_decorator_axis_sprite);
	IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, (IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format, vertex_buffer->stride);
	IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8 *)cache_block.get_sprite_triangle_buffer()->hardware_format, 0);

	cross_product3d(&render.camera.up, &render.camera.forward, &left);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SPRITE_UP_OFFSET, &render.camera.up, 1);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SPRITE_LEFT_OFFSET, &left, 1);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SPRITE_FORWARD_OFFSET, &render.camera.forward, 1);

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 128);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, FALSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, _shader_property_type_diffuse_map, &bitmap_group_index);
	rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, 0, 0.0f);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 1);
	IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, cache_block.get_sprite_vertex_count(), group.first_index_index, group.index_count / 3);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
}

void rasterizer_decorator_cross_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static real block_areas[3] =
	{
		k_decorator_block_size * k_decorator_block_size,
		k_decorator_block_size * k_decorator_block_size * 2.0f,
		8.0f * k_decorator_block_size * k_decorator_block_size
	};
	static real block_area_fractions[3] =
	{
		k_decorator_block_size * k_decorator_block_size / 4.0f,
		k_decorator_block_size * k_decorator_block_size / 2.0f,
		k_decorator_block_size * k_decorator_block_size
	};
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	rasterizer_vertex_buffer const *vertex_buffer = cache_block.get_sprite_vertex_buffer();
	real_vector3d left;
	long bitmap_group_index;

	rasterizer_set_vertex_shader(_vertex_shader_decorator_cross_sprite);
	IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, (IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format, vertex_buffer->stride);
	IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8 *)cache_block.get_sprite_triangle_buffer()->hardware_format, 0);

	cross_product3d(&render.camera.up, &render.camera.forward, &left);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SPRITE_UP_OFFSET, &render.camera.up, 1);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SPRITE_LEFT_OFFSET, &left, 1);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SPRITE_FORWARD_OFFSET, &render.camera.forward, 1);

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 128);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, FALSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, _shader_property_type_diffuse_map, &bitmap_group_index);
	rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, 0, 0.0f);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 1);
	IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, cache_block.get_sprite_vertex_count(), group.first_index_index, group.index_count / 3);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
}

void rasterizer_decorator_model_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static real block_areas[3] =
	{
		k_decorator_block_size * k_decorator_block_size,
		k_decorator_block_size * k_decorator_block_size * 2.0f,
		8.0f * k_decorator_block_size * k_decorator_block_size
	};
	static real block_area_fractions[3] =
	{
		k_decorator_block_size * k_decorator_block_size / 4.0f,
		k_decorator_block_size * k_decorator_block_size / 2.0f,
		k_decorator_block_size * k_decorator_block_size
	};
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_visible_cell const &visible_cell = c_decorator_placement_definition::get_visible_cell(render_user_data.visible_cell_index);
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);
	scenario *scenario = global_scenario_get();
	tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	rasterizer_vertex_buffer const *vertex_buffer;
	real_point3d cell_offset;
	real_vector4d skinning_matrix[3];
	real_matrix4x3 matrix;
	long bitmap_group_index;
	long placement_offset;

	cell_offset.x = visible_cell.center.x - k_decorator_block_size * 0.5f;
	cell_offset.y = visible_cell.center.y - k_decorator_block_size * 0.5f;
	cell_offset.z = visible_cell.center.z - k_decorator_block_size * 0.5f;

	vertex_buffer = decorator_set->get_vertex_buffer();
	rasterizer_set_vertex_shader(_vertex_shader_decorator_model);
	IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, (IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format, vertex_buffer->stride);
	IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8 *)decorator_set->get_triangle_buffer()->hardware_format, 0);

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CW);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 128);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, FALSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, _shader_property_type_diffuse_map, &bitmap_group_index);
	rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, 0, 0.0f);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

	for (placement_offset = 0; placement_offset < group.placement_count; placement_offset++)
	{
		static bool warned_about_placement = false;
		static long warning_countdown;
		long placement_index = group.first_placement_index + placement_offset;

		if (placement_index >= 0 && placement_index < cache_block.get_placement_count())
		{
			s_decorator_placement const &placement = cache_block.get_placement(placement_index);

			if (placement.class_index < decorator_set->get_class_count())
			{
				c_decorator_class_definition const &decorator_class = decorator_set->get_class(placement.class_index);
				c_decorator_permutation_definition const &permutation = decorator_class.get_permutation(placement.permutation_index);

				if (permutation.get_index() < decorator_set->get_model_count())
				{
					c_decorator_model_definition const &model = decorator_set->get_model(permutation.get_index());

					if (model.get_index_count() > 0)
					{
						real_point3d position = decompress_position(placement.x, placement.y, placement.z);
						real scale = decompress_scale(placement.compressed_scale);
						bool visible = true;

						position.x += cell_offset.x;
						position.y += cell_offset.y;
						position.z += cell_offset.z;
						scale = permutation.calculate_scale(scale);

						if (!game_in_editor())
						{
							real distance_squared = distance_squared3d(&render.camera.position, &position);
							real fade = distance_squared - block_areas[permutation.get_fade_distance()];

							if (fade > 0.0f)
							{
								if (fade > block_area_fractions[permutation.get_fade_distance()])
								{
									visible = false;
								}
								else
								{
									scale *= 1.0f - fade / block_area_fractions[permutation.get_fade_distance()];
								}
							}
						}

						if (visible && scale > 0.0f)
						{
							if (permutation.align_to_normal())
							{
								real angle = decompress_rotation(placement.compressed_rotation) * k_full_circle;
								real sin_angle = sine(angle);
								real cos_angle = cosine(angle);
								real_vector3d tangent_vector;
								real_vector3d binormal_vector;

								matrix.up = decompress_up_vector(placement.compressed_up);
								perpendicular3d(&matrix.up, &tangent_vector);
								cross_product3d(&matrix.up, &tangent_vector, &binormal_vector);
								fast_normalize3d(&matrix.up);

								matrix.forward.i = tangent_vector.i * cos_angle + binormal_vector.i * sin_angle;
								matrix.forward.j = tangent_vector.j * cos_angle + binormal_vector.j * sin_angle;
								matrix.forward.k = tangent_vector.k * cos_angle + (binormal_vector.k * sin_angle);
								matrix.left.i = -tangent_vector.i * sin_angle + binormal_vector.i * cos_angle;
								matrix.left.j = -tangent_vector.j * sin_angle + binormal_vector.j * cos_angle;
								matrix.left.k = -tangent_vector.k * sin_angle + binormal_vector.k * cos_angle;
							}
							else
							{
								matrix4x3_rotation_from_angles(&matrix, decompress_rotation(placement.compressed_rotation) * k_full_circle, 0.0f, 0.0f);
							}

							matrix.position = position;

							set_real_vector4d(&skinning_matrix[0], matrix.forward.i * scale, matrix.left.i * scale, matrix.up.i * scale, matrix.position.x);
							set_real_vector4d(&skinning_matrix[1], matrix.forward.j * scale, matrix.left.j * scale, matrix.up.j * scale, matrix.position.y);
							set_real_vector4d(&skinning_matrix[2], matrix.forward.k * scale, matrix.left.k * scale, matrix.up.k * scale, matrix.position.z);

							IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_TEXTUREFACTOR, placement.lightmap_color);
							IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__NODEMATRIX_OFFSET, skinning_matrix, 3);

							IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, decorator_set->get_vertex_count(), model.get_index_start(), model.get_index_count() / 3);
						}
					}
				}
			}
		}
		else if (!warned_about_placement)
		{
			error(_error_silent, "decorator placement %d out of range. not rendering", cache_block.get_placement_count());
			warned_about_placement = true;
			warning_countdown = k_decorator_placement_warning_interval;
		}
		else
		{
			if (warning_countdown-- > 0)
			{
				warned_about_placement = false;
			}
		}
	}

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
}

/* ---------- private code */

static void rasterizer_visible_section_cluster_color_begin(structure_cluster const *cluster)
{
	bool success = true;
	real_vector4d cluster_color;

	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_GetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__CLUSTER_COLOR_OFFSET, &cluster_color, VSH_CONSTANTS__CLUSTER_COLOR_COUNT), "IDirect3DDevice8_GetVertexShaderConstant(global_d3d_device, 8, cluster_color, 1)");
	editor_get_cluster_color(cluster, (real_rgb_color *)&cluster_color);
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__CLUSTER_COLOR_OFFSET, &cluster_color, VSH_CONSTANTS__CLUSTER_COLOR_COUNT), "IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, 8, cluster_color, 1)");
}

static void rasterizer_visible_section_cluster_color_end(void)
{
	bool success = true;
	real_vector4d cluster_color;

	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_GetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__CLUSTER_COLOR_OFFSET, &cluster_color, VSH_CONSTANTS__CLUSTER_COLOR_COUNT), "IDirect3DDevice8_GetVertexShaderConstant(global_d3d_device, 8, cluster_color, 1)");
	cluster_color.i = cluster_color.j = cluster_color.k = 0.4f;
	RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__CLUSTER_COLOR_OFFSET, &cluster_color, VSH_CONSTANTS__CLUSTER_COLOR_COUNT), "IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, 8, cluster_color, 1)");
}
