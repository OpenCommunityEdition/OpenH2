/* ---------- headers */

#include "cseries/cseries.h"
#include "decorators/decorator_definitions.h"
#include "decorators/decorators.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_decorators.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_decorators.cpp"

enum
{
	VSH_CONSTANTS__DECORATOR_FADE_START_INDEX = 53,
	VSH_CONSTANTS__DECORATOR_FADE_COUNT = 1,
	VSH_CONSTANTS__DECORATOR_INSTANCE_START_INDEX = 203,
	VSH_CONSTANTS__DECORATOR_INSTANCE_COUNT = 5
};

/* ---------- private code */

/* its name is ours */
static DWORD real_as_dword(real value)
{
	return *(DWORD *)&value;
}

/* ---------- public code */

bool rasterizer_decorator_model_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	bool renderable;
	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;
	geometry->implementation_index = 0;

	renderable = geometry->implementation_index != (byte)NONE;
	renderable = renderable && layer_index != _render_layer_texaccum;

	if (renderable)
	{
		c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();

		match_assert(THIS_FILE, 39, &placement_definition);

		s_decorator_group const &decorator_group = placement_definition.get_decorator_group(decorator_user_data.group_index);

		match_assert(THIS_FILE, 41, &decorator_group);

		scenario *scenario = global_scenario_get();
		tag_reference const *decorator_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, decorator_group.decorator_set_index, tag_reference);

		match_assert(THIS_FILE, 44, decorator_palette_entry);

		c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(decorator_palette_entry->index);

		match_assert(THIS_FILE, 46, decorator_set);

		c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(decorator_group.m_decorator_cache_block_index);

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
	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(decorator_user_data.group_index);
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
	else
	{
		return false;
	}
}

bool rasterizer_decorator_sprite_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(decorator_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	scenario *scenario = global_scenario_get();
	tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);

	match_assert(THIS_FILE, 133, decorator_set);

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
			match_unreachable(THIS_FILE, 159);
		}

		geometry->extern_info = NULL;

		return rasterizer_vertex_shader_classification_exists(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
	}
	else
	{
		return false;
	}
}

void rasterizer_decorator_model_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;

	rasterizer_shader_signal_new_extern_info(NULL);
	global_rasterizer_state.lightmap_bitmap_index = NONE;

	if (layer_index == _render_layer_texaccum || layer_index == _render_layer_overlay || layer_index == _render_layer_transparent)
	{
		rasterizer_submit_stipple(1.0f);
	}

	rasterizer_shader_signal_new_extern_info(NULL);

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_visible_cell const &visible_cell = c_decorator_placement_definition::get_visible_cell(decorator_user_data.visible_cell_index);
	s_decorator_group const &group = placement_definition.get_decorator_group(decorator_user_data.group_index);
	scenario *scenario = global_scenario_get();
	tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);

	match_assert(THIS_FILE, 217, decorator_set);

	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);

	if (cache_block.loaded_in_cache() && decorator_set->loaded_in_cache())
	{
		real_point3d cell_origin;
		real_vector4d decorator_scale;

		if (decorator_set->get_index_buffer() == 0)
		{
			((c_decorator_set_definition *)decorator_set)->create_index_buffer();
		}

		real accuracy_min = decorator_set->get_accuracy_min();
		real accuracy_multiplier = decorator_set->get_accuracy_multiplier();

		decorator_scale.i = c_decorator_permutation_definition::get_world_fade_multiplier(decorator_user_data.fade_distance);
		decorator_scale.j = c_decorator_permutation_definition::get_world_fade_offset(decorator_user_data.fade_distance);
		decorator_scale.k = 0.0f;
		decorator_scale.l = 1.0f;
		rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__DECORATOR_FADE_START_INDEX, &decorator_scale, VSH_CONSTANTS__DECORATOR_FADE_COUNT, true);

		cell_origin.x = visible_cell.center.x - k_decorator_block_size * 0.5f;
		cell_origin.y = visible_cell.center.y - k_decorator_block_size * 0.5f;
		cell_origin.z = visible_cell.center.z - k_decorator_block_size * 0.5f;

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
				real_matrix4x3 matrix;
				s_decorator_placement const &placement = cache_block.get_placement(placement_index);
				c_decorator_class_definition const &decorator_class = decorator_set->get_class(placement.class_index);
				c_decorator_permutation_definition const &permutation = decorator_class.get_permutation(placement.permutation_index);

				if (permutation.get_index() < decorator_set->get_model_count())
				{
					c_decorator_model_definition const &model = decorator_set->get_model(permutation.get_index());

					if (model.get_index_count() > 0)
					{
						real_vector3d light_vector = decompress_light_vector(placement.compressed_light_direction);
						real_point3d position = decompress_position(placement.x, placement.y, placement.z);
						real scale = decompress_scale(placement.compressed_scale);
						real intensity = (placement.light_intensity - accuracy_min) * accuracy_multiplier;
						real_rgb_color lightmap;
						real_rgb_color tint;

						if (light_vector.k >= 0.0f)
						{
							light_vector.i = -light_vector.i;
							light_vector.j = -light_vector.j;
							light_vector.k = -light_vector.k;
						}

						permutation.apply_tinting(placement, lightmap, tint);
						lightmap.red *= tint.red;
						lightmap.green *= tint.green;
						lightmap.blue *= tint.blue;

						position.x = position.x + cell_origin.x;
						position.y = position.y + cell_origin.y;
						position.z = position.z + cell_origin.z;

						scale = permutation.calculate_scale(scale);

						if (permutation.align_to_normal())
						{
							real angle = decompress_rotation(placement.compressed_rotation) * k_full_circle;
							real sin_angle = sine(angle);
							real cos_angle = cosine(angle);
							real_vector3d f;
							real_vector3d l;

							matrix.up = decompress_up_vector(placement.compressed_up);
							perpendicular3d(&matrix.up, &f);
							cross_product3d(&matrix.up, &f, &l);
							fast_normalize3d(&matrix.up);

							matrix.forward.i = f.i * cos_angle + l.i * sin_angle;
							matrix.forward.j = f.j * cos_angle + l.j * sin_angle;
							matrix.forward.k = f.k * cos_angle + l.k * sin_angle;
							matrix.left.i = -f.i * sin_angle + l.i * cos_angle;
							matrix.left.j = -f.j * sin_angle + l.j * cos_angle;
							matrix.left.k = -f.k * sin_angle + l.k * cos_angle;
						}
						else
						{
							matrix4x3_rotation_from_angles(&matrix, decompress_rotation(placement.compressed_rotation) * k_full_circle, 0.0f, 0.0f);
						}

						matrix.position = position;

						long const v_reg_start = 11;
						long const v_reg_count = VSH_CONSTANTS__DECORATOR_INSTANCE_COUNT;
						real v_regs[v_reg_count][4];

						v_regs[0][0] = light_vector.i;
						v_regs[0][1] = light_vector.j;
						v_regs[0][2] = light_vector.k;
						v_regs[0][3] = PIN(intensity, 0.0f, 1.0f);
						v_regs[1][0] = matrix.forward.i * scale;
						v_regs[1][1] = matrix.left.i * scale;
						v_regs[1][2] = matrix.up.i * scale;
						v_regs[1][3] = matrix.position.x;
						v_regs[2][0] = matrix.forward.j * scale;
						v_regs[2][1] = matrix.left.j * scale;
						v_regs[2][2] = matrix.up.j * scale;
						v_regs[2][3] = matrix.position.y;
						v_regs[3][0] = matrix.forward.k * scale;
						v_regs[3][1] = matrix.left.k * scale;
						v_regs[3][2] = matrix.up.k * scale;
						v_regs[3][3] = matrix.position.z;
						v_regs[4][0] = lightmap.red;
						v_regs[4][1] = lightmap.green;
						v_regs[4][2] = lightmap.blue;
						v_regs[4][3] = 1.0f;

						if (decorator_set->get_index_buffer() == 0 || decorator_set->get_index_buffer() == NONE)
						{
							((c_decorator_set_definition *)decorator_set)->create_index_buffer();
						}

						rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__DECORATOR_INSTANCE_START_INDEX, v_regs, v_reg_count, true);
						rasterizer_submit_indices(D3DPT_TRIANGLELIST, decorator_set->get_index_buffer(), model.get_index_start(), model.get_index_count(), 0, decorator_set->get_vertex_count() - 1, shader_index);
					}
				}
			}
		}
	}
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

	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(decorator_user_data.group_index);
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
			real_vector4d decorator_scale;

			decorator_scale.i = c_decorator_permutation_definition::get_world_fade_multiplier(decorator_user_data.fade_distance);
			decorator_scale.j = c_decorator_permutation_definition::get_world_fade_offset(decorator_user_data.fade_distance);
			decorator_scale.k = 0.0f;
			decorator_scale.l = 1.0f;

			rasterizer_shader_signal_new_extern_info(NULL);
			rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__DECORATOR_FADE_START_INDEX, &decorator_scale, VSH_CONSTANTS__DECORATOR_FADE_COUNT, true);
			rasterizer_submit_geometry_decompression(0, NULL);
			rasterizer_submit_geometry_vertex_shader(geometry->pass_implementation->vertex_shader_index, _geometry_classification_world, 0);
			rasterizer_submit_vertex_buffer(vertex_buffer);
			rasterizer_submit_stream_and_declaration_flush();
			rasterizer_shader_submit(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index, 10000.0f);

			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, real_as_dword(rasterizer_debug_options.decal_depth_bias));
			rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, real_as_dword(rasterizer_debug_options.decal_depth_bias_slope_scale));
			if (decorator_class.get_type() == _decorator_type_floating_decal)
			{
				if (cache_block.get_decal_index_buffer() == 0 || cache_block.get_decal_index_buffer() == NONE)
				{
					cache_block.create_decal_index_buffer();
				}

				rasterizer_submit_indices(D3DPT_TRIANGLELIST, cache_block.get_decal_index_buffer(), group.first_index_index, group.index_count, 0, group.vertex_count - 1, NONE);
			}
			else if (decorator_class.get_type() == _decorator_type_projected_decal)
			{
				rasterizer_submit_primitive(D3DPT_TRIANGLELIST, group.first_vertex_index, group.vertex_count);
			}
			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);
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

	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(decorator_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);

	if (cache_block.loaded_in_cache())
	{
		rasterizer_vertex_buffer const *vertex_buffer = cache_block.get_sprite_vertex_buffer();

		if (vertex_buffer->hardware_format != NULL)
		{
			real_vector4d decorator_scale;

			rasterizer_shader_signal_new_extern_info(NULL);
			rasterizer_submit_geometry_decompression(0, NULL);

			decorator_scale.i = c_decorator_permutation_definition::get_world_fade_multiplier(decorator_user_data.fade_distance);
			decorator_scale.j = c_decorator_permutation_definition::get_world_fade_offset(decorator_user_data.fade_distance);
			decorator_scale.k = 0.0f;
			decorator_scale.l = 1.0f;
			rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__DECORATOR_FADE_START_INDEX, &decorator_scale, VSH_CONSTANTS__DECORATOR_FADE_COUNT, true);

			rasterizer_submit_vertex_shader(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
			rasterizer_submit_vertex_buffer(vertex_buffer);
			rasterizer_shader_submit(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index, 10000.0f);
			rasterizer_submit_stream_and_declaration_flush();

			if (cache_block.get_sprite_index_buffer() == 0 || cache_block.get_sprite_index_buffer() == NONE)
			{
				cache_block.create_sprite_index_buffer();
			}

			rasterizer_submit_indices(D3DPT_TRIANGLELIST, cache_block.get_sprite_index_buffer(), group.first_index_index, group.index_count, 0, group.vertex_count - 1, NONE);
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
