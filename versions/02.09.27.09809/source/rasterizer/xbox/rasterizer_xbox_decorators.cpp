#ifdef _XBOX

/* ---------- headers */

#include "cseries/cseries.h"
#include "decorators/decorator_definitions.h"
#include "decorators/decorators.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_decorators.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_decorators.cpp"

enum
{
	VSH_CONSTANTS__DECORATOR_FADE_START_INDEX = -43,
	VSH_CONSTANTS__DECORATOR_FADE_COUNT = 1
};

/* ---------- public code */

bool rasterizer_decorator_model_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;
	geometry->implementation_index = 0;

	bool renderable = geometry->implementation_index != (byte)NONE;
	renderable = renderable && layer_index != _render_layer_texaccum;

	if (renderable)
	{
		c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
		s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);
		scenario *scenario = global_scenario_get();
		tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
		c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);
		c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);

		if (decorator_set->loaded_in_cache() && cache_block.loaded_in_cache())
		{
			geometry->geometry_type = _rendered_geometry_type_rigid;
			geometry->primary_sort_key = NONE;
			geometry->secondary_sort_key = user_data;
			geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index);
			geometry->vertex_shader_class = _vertex_shader_class_rigid;
			geometry->extern_info = NULL;
			renderable = rasterizer_vertex_shader_classification_exists(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
		}
		else
		{
			renderable = false;
		}
	}

	return renderable;
}

bool rasterizer_decorator_decal_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);

	if (cache_block.loaded_in_cache() && group.vertex_count > 0)
	{
		geometry->implementation_index = 0;
		geometry->geometry_type = _rendered_geometry_type_decorator;
		geometry->primary_sort_key = NONE;
		geometry->secondary_sort_key = user_data;
		geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index);
		geometry->vertex_shader_class = _vertex_shader_class_worldspace;
		geometry->extern_info = NULL;

		return rasterizer_vertex_shader_classification_exists(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
	}

	return false;
}

bool rasterizer_decorator_sprite_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	scenario *scenario = global_scenario_get();
	tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);
	c_decorator_class_definition const &decorator_class = decorator_set->get_class(group.class_index);

	if (cache_block.loaded_in_cache() && group.vertex_count > 0)
	{
		geometry->implementation_index = 0;
		geometry->geometry_type = _rendered_geometry_type_decorator;
		geometry->primary_sort_key = NONE;
		geometry->secondary_sort_key = user_data;
		geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index);

		switch (decorator_class.get_type())
		{
		case _decorator_type_screen_facing_quad:
			geometry->vertex_shader_class = _vertex_shader_class_particle;
			break;
		case _decorator_type_axis_rotating_quad:
			geometry->vertex_shader_class = _vertex_shader_class_particle_axis_aligned;
			break;
		case _decorator_type_cross_quad:
			geometry->vertex_shader_class = _vertex_shader_class_worldspace;
			break;
		default:
			match_unreachable(THIS_FILE, 156);
		}

		geometry->extern_info = NULL;

		return rasterizer_vertex_shader_classification_exists(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
	}

	return false;
}

void rasterizer_decorator_model_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	s_decorator_render_data render_user_data;

	render_user_data.value = user_data;

	rasterizer_shader_signal_new_extern_info(NULL);
	global_rasterizer_state.lightmap_bitmap_index = NONE;

	if (layer_index == _render_layer_texaccum || layer_index == _render_layer_overlay || layer_index == _render_layer_transparent)
	{
		rasterizer_submit_stipple(1.0f);
	}

	rasterizer_submit_renderstate(D3DRS_TWOSIDEDLIGHTING, TRUE);
	rasterizer_shader_signal_new_extern_info(NULL);

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_visible_cell const &visible_cell = c_decorator_placement_definition::get_visible_cell(render_user_data.visible_cell_index);
	s_decorator_group const &group = placement_definition.get_decorator_group(render_user_data.group_index);
	scenario *scenario = global_scenario_get();
	tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	word const *decorator_indices = decorator_set->get_indices();

	if (cache_block.loaded_in_cache() && decorator_set->loaded_in_cache())
	{
		real accuracy_min = decorator_set->get_accuracy_min();
		real accuracy_multiplier = decorator_set->get_accuracy_multiplier();
		real_vector4d fade_constants;
		real_point3d cell_offset;

		fade_constants.i = c_decorator_permutation_definition::get_world_fade_multiplier(render_user_data.fade_distance);
		fade_constants.j = c_decorator_permutation_definition::get_world_fade_offset(render_user_data.fade_distance);
		fade_constants.k = 0.0f;
		fade_constants.l = 1.0f;
		D3DDevice::SetVertexShaderConstantFast(VSH_CONSTANTS__DECORATOR_FADE_START_INDEX, &fade_constants, VSH_CONSTANTS__DECORATOR_FADE_COUNT);

		cell_offset.x = visible_cell.center.x - k_decorator_block_size * 0.5f;
		cell_offset.y = visible_cell.center.y - k_decorator_block_size * 0.5f;
		cell_offset.z = visible_cell.center.z - k_decorator_block_size * 0.5f;

		rasterizer_submit_geometry_vertex_shader(geometry->pass_implementation->vertex_shader_index, _geometry_classification_rigid, 0);
		rasterizer_submit_vertex_buffer(decorator_set->get_vertex_buffer());
		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_submit_geometry_decompression(0, NULL);
		rasterizer_shader_submit(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index, 10000.0f);

		for (long placement_offset = 0; placement_offset < group.placement_count; placement_offset++)
		{
			long placement_index = group.first_placement_index + placement_offset;

			if (placement_index >= 0 && placement_index < cache_block.get_placement_count())
			{
				s_decorator_placement const &placement = cache_block.get_placement(placement_index);
				c_decorator_class_definition const &decorator_class = decorator_set->get_class(placement.class_index);
				c_decorator_permutation_definition const &permutation = decorator_class.get_permutation(placement.permutation_index);
				real_matrix4x3 matrix;

				if (permutation.get_index() < decorator_set->get_model_count())
				{
					c_decorator_model_definition const &model = decorator_set->get_model(permutation.get_index());

					if (model.get_index_count() > 0)
					{
						real_vector3d light_vector = decompress_light_vector(placement.compressed_light_direction);
						real_point3d position = decompress_position(placement.x, placement.y, placement.z);
						real scale = decompress_scale(placement.compressed_scale);
						real intensity = (placement.light_intensity - accuracy_min) * accuracy_multiplier;
						real_rgb_color lightmap_color;
						real_rgb_color tint;

						permutation.apply_tinting(placement, lightmap_color, tint);
						lightmap_color.red *= tint.red;
						lightmap_color.green *= tint.green;
						lightmap_color.blue *= tint.blue;

						position.x = position.x + cell_offset.x;
						position.y = position.y + cell_offset.y;
						position.z = position.z + cell_offset.z;

						scale = permutation.calculate_scale(scale);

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
							matrix.forward.k = tangent_vector.k * cos_angle + binormal_vector.k * sin_angle;
							matrix.left.i = -tangent_vector.i * sin_angle + binormal_vector.i * cos_angle;
							matrix.left.j = -tangent_vector.j * sin_angle + binormal_vector.j * cos_angle;
							matrix.left.k = -tangent_vector.k * sin_angle + binormal_vector.k * cos_angle;
						}
						else
						{
							matrix4x3_rotation_from_angles(&matrix, decompress_rotation(placement.compressed_rotation) * k_full_circle, 0.0f, 0.0f);
						}

						matrix.position = position;

						D3DDevice::SetVertexData4f(11, light_vector.i, light_vector.j, light_vector.k, PIN(intensity, 0.0f, 1.0f));
						D3DDevice::SetVertexData4f(12, matrix.forward.i * scale, matrix.left.i * scale, matrix.up.i * scale, matrix.position.x);
						D3DDevice::SetVertexData4f(13, matrix.forward.j * scale, matrix.left.j * scale, matrix.up.j * scale, matrix.position.y);
						D3DDevice::SetVertexData4f(14, matrix.forward.k * scale, matrix.left.k * scale, matrix.up.k * scale, matrix.position.z);
						D3DDevice::SetVertexData4f(15, lightmap_color.red, lightmap_color.green, lightmap_color.blue, 1.0f);

						rasterizer_submit_indices(D3DPT_TRIANGLELIST, &decorator_indices[model.get_index_start()], model.get_index_count(), shader_index);
					}
				}
			}
		}
	}

	rasterizer_submit_renderstate(D3DRS_TWOSIDEDLIGHTING, FALSE);
}

void rasterizer_decorator_decal_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static real block_areas[3]=
	{
		k_decorator_block_size * k_decorator_block_size,
		k_decorator_block_size * k_decorator_block_size * 2.0f,
		8.0f * k_decorator_block_size * k_decorator_block_size
	};
	static real block_area_fractions[3]=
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
	scenario *scenario = global_scenario_get();
	tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);
	c_decorator_class_definition const &decorator_class = decorator_set->get_class(group.class_index);

	if (cache_block.loaded_in_cache())
	{
		rasterizer_vertex_buffer const *vertex_buffer = cache_block.get_decal_vertex_buffer();

		if (vertex_buffer->hardware_format != NULL)
		{
			real_vector4d fade_constants;

			fade_constants.i = c_decorator_permutation_definition::get_world_fade_multiplier(render_user_data.fade_distance);
			fade_constants.j = c_decorator_permutation_definition::get_world_fade_offset(render_user_data.fade_distance);
			fade_constants.k = 0.0f;
			fade_constants.l = 1.0f;

			rasterizer_shader_signal_new_extern_info(NULL);
			D3DDevice::SetVertexShaderConstantFast(VSH_CONSTANTS__DECORATOR_FADE_START_INDEX, &fade_constants, VSH_CONSTANTS__DECORATOR_FADE_COUNT);
			rasterizer_submit_geometry_decompression(0, NULL);
			rasterizer_submit_geometry_vertex_shader(geometry->pass_implementation->vertex_shader_index, _geometry_classification_world, 0);
			rasterizer_submit_vertex_buffer(vertex_buffer);
			rasterizer_submit_stream_and_declaration_flush();
			rasterizer_shader_submit(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index, 10000.0f);
			rasterizer_synchronize_textures();

			D3DDevice::SetRenderState(D3DRS_ZBIAS, 1);
			if (decorator_class.get_type() == _decorator_type_floating_decal)
			{
				D3DDevice::DrawVertices(D3DPT_QUADLIST, group.first_vertex_index, group.vertex_count);
			}
			else if (decorator_class.get_type() == _decorator_type_projected_decal)
			{
				D3DDevice::DrawVertices(D3DPT_TRIANGLELIST, group.first_vertex_index, group.vertex_count);
			}
			D3DDevice::SetRenderState(D3DRS_ZBIAS, 0);
		}
	}
}

void rasterizer_decorator_screen_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static real block_areas[3]=
	{
		k_decorator_block_size * k_decorator_block_size,
		k_decorator_block_size * k_decorator_block_size * 2.0f,
		8.0f * k_decorator_block_size * k_decorator_block_size
	};
	static real block_area_fractions[3]=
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

	if (cache_block.loaded_in_cache())
	{
		rasterizer_vertex_buffer const *vertex_buffer = cache_block.get_sprite_vertex_buffer();

		if (vertex_buffer->hardware_format != NULL)
		{
			real_vector4d fade_constants;

			rasterizer_shader_signal_new_extern_info(NULL);
			rasterizer_submit_geometry_decompression(0, NULL);

			fade_constants.i = c_decorator_permutation_definition::get_world_fade_multiplier(render_user_data.fade_distance);
			fade_constants.j = c_decorator_permutation_definition::get_world_fade_offset(render_user_data.fade_distance);
			fade_constants.k = 0.0f;
			fade_constants.l = 1.0f;
			D3DDevice::SetVertexShaderConstantFast(VSH_CONSTANTS__DECORATOR_FADE_START_INDEX, &fade_constants, VSH_CONSTANTS__DECORATOR_FADE_COUNT);

			rasterizer_submit_vertex_shader(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
			rasterizer_submit_vertex_buffer(vertex_buffer);
			rasterizer_submit_stream_and_declaration_flush();
			rasterizer_shader_submit(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index, 10000.0f);
			rasterizer_synchronize_textures();

			D3DDevice::SetRenderState(D3DRS_ZBIAS, 1);
			D3DDevice::DrawVertices(D3DPT_QUADLIST, group.first_vertex_index, group.vertex_count);
			D3DDevice::SetRenderState(D3DRS_ZBIAS, 0);
		}
	}
}

void rasterizer_decorator_axis_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	rasterizer_decorator_screen_sprite_render(shader_index, primitive_list_index, level_of_detail, layer_index, pass_index, user_data, geometry);
}

void rasterizer_decorator_cross_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	rasterizer_decorator_screen_sprite_render(shader_index, primitive_list_index, level_of_detail, layer_index, pass_index, user_data, geometry);
}

#endif // _XBOX
