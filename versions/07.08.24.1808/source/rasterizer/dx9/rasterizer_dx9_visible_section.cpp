/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "render/render_prt.h"
#include "render/render_section_visibility.h"
#include "render/render_submit.h"
#include "render/render_visible_geometry.h"
#include "render/render_water.h"
#include "render/shader_extern_info.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"


/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_visible_section.cpp"

enum
{
	_geometry_part_no_strips_bit = 3
};

enum
{
	k_hack_palette_texture_stage = 3,
	k_cache_line_size = 32
};

enum
{
	_lightmap_vertex_buffer_incident_radiosity = 0,
	_lightmap_vertex_buffer_color
};

/* ---------- macros */

/* see models/model_skinning.cpp */
inline void sse_prefetch(void const *address)
{
}

/* ---------- structures */

struct lightmap_vertex_buffer_bucket_cache_data
{
	tag_block vertex_buffers; /* rasterizer_vertex_buffer */
};

/* ---------- prototypes */

static void rasterizer_visible_section_extra_state_begin(long array_index, long layer_index, bool water, bool hack_palette);
static void rasterizer_visible_section_extra_state_end(long layer_index, long array_index, bool hack_palette);
static void rasterizer_visible_section_set_compression(s_render_visible_section const *section, geometry_part const *part);
static void rasterizer_visible_section_set_skinning(s_render_visible_section const *section);
static void real_matrix4x3_to_s_model_skinning_matrix(s_model_skinning_matrix *skinning_matrix, real_matrix4x3 const *matrix);
static void rasterizer_visible_section_submit_shader(long array_index, geometry_part const *part, long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, byte screen_pixels_div_4);
static long rasterizer_visible_section_submit_indices(geometry_section const *section, geometry_part const *part, long shader_index, bool strips, long min_vertex, long max_vertex, bool subparts, unsigned long *subpart_bitvector);
static rasterizer_vertex_buffer *structure_lightmap_group_get_bucket_incident_vb(structure_lightmap_group const *group, long index, bool instance, long section_index);
static rasterizer_vertex_buffer *structure_lightmap_group_get_bucket_color_vb(structure_lightmap_group const *group, long index, bool instance, long section_index);
static void rasterizer_visible_section_update_profiling(long layer_index, s_render_visible_section const *section, long index_count);

/* ---------- code */

bool rasterizer_visible_section_part_build(
	long shader_index,
	short primitive_list_index,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long user_data,
	s_rendered_geometry *rendered_geometry)
{
	bool success = false;
	short visible_index;
	short part_index;

	part_index = user_data & 0xFF;
	visible_index = (user_data >> 8) & 0xFFFF;

	s_render_visible_section const *visible_section = render_visible_geometry_get_section(visible_index);
	long implementation_index = NONE;

	implementation_index = rasterizer_xbox_get_default_shader_implementation_index(shader_index, level_of_detail, pass_index, layer_index,
		visible_section->geometry_index != NONE, TEST_BIT(visible_section->flags, _render_visible_section_first_person_bit));

	switch (layer_index)
	{
	case _render_layer_lightmap_indirect:
		switch (visible_section->lighting_model)
		{
		case _lighting_model_lightmap:
			implementation_index = 0;
			break;
		case _lighting_model_vertex:
			implementation_index = 1;
			break;
		case _lighting_model_light_probe:
			implementation_index = 2;
			break;
		case _lighting_model_prt:
			implementation_index = 4;
			break;
		default:
			implementation_index = 3;
			break;
		}
		break;
	case _render_layer_active_camo:
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
			if (!TEST_BIT(shader->flags, _shader_no_active_camo_bit))
			{
				unsigned long available_layers = shader_get_available_layers(shader_index, level_of_detail);

				shader_index = global_rasterizer_data->default_shader.index;
				level_of_detail = 0;
				if (visible_section->extern_info)
				{
					if (!TEST_BIT(available_layers, _render_layer_transparent))
					{
						if (visible_section->extern_info->active_camo_amount < 255)
						{
							implementation_index = 0;
						}
						else
						{
							implementation_index = 1;
						}
					}
					else
					{
						implementation_index = 2;
					}
				}
			}
		}
		break;
	case _render_layer_active_camo_stencil_modulate:
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
			if (!TEST_BIT(shader->flags, _shader_no_active_camo_bit))
			{
				shader_index = global_rasterizer_data->default_shader.index;
				level_of_detail = 0;
				if (visible_section->extern_info
					&& render.fog.patchy_fog_definition_index != NONE
					&& !render.fog.patchy_fog_sort_behind_transparents
					&& MAX(render.fog.patchy_min_density, render.fog.patchy_max_density) > 0.0f
					&& visible_section->extern_info->active_camo_amount < 255)
				{
					implementation_index = 0;
				}
			}
		}
		break;
	case _render_layer_fog:
		{
			bool separate_planar_fog = render.fog.planar_separate_mode && !global_rasterizer_state.rendering_active_camo && !global_rasterizer_state.first_person;

			if (TEST_BIT(visible_section->flags, _render_visible_section_planar_fog_bit))
			{
				if (TEST_BIT(visible_section->flags, _render_visible_section_no_planar_fog_bit))
				{
					if (separate_planar_fog)
					{
						implementation_index = NONE;
					}
					else
					{
						implementation_index = 1;
					}
				}
				else
				{
					if (separate_planar_fog)
					{
						implementation_index = 2;
					}
					else
					{
						implementation_index = 0;
					}
				}
			}
			else
			{
				implementation_index = NONE;
			}

			if (implementation_index != NONE && rasterizer_debug_options.debug_fog_geometry)
			{
				implementation_index = 3;
			}
		}
		break;
	}

	rendered_geometry->implementation_index = (byte)implementation_index;
	if (implementation_index != NONE)
	{
		success = true;

		switch (visible_section->geometry_classification)
		{
		case _geometry_classification_world:
			rendered_geometry->geometry_type = _rendered_geometry_type_rigid;
			break;
		case _geometry_classification_rigid_boned:
		case _geometry_classification_skinned:
			rendered_geometry->geometry_type = _rendered_geometry_type_skinned;
			rendered_geometry->secondary_sort_key = (DATUM_INDEX_TO_ABSOLUTE_INDEX(visible_section->geometry_index) << 11) | visible_section->section_index;
			break;
		case _geometry_classification_rigid:
			rendered_geometry->geometry_type = _rendered_geometry_type_rigid;
			rendered_geometry->secondary_sort_key = (DATUM_INDEX_TO_ABSOLUTE_INDEX(visible_section->geometry_index) << 11) | visible_section->section_index;
			break;
		default:
			match_unreachable(THIS_FILE, 261);
			break;
		}

		geometry_section_info const *section_info = render_visible_geometry_get_geometry_section_info(visible_index, TEST_BIT(visible_section->flags, _render_visible_section_instanced_geometry_bit));
		geometry_section const *geometry_section = render_visible_geometry_get_geometry_section(visible_index, TEST_BIT(visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry_section->parts, part_index, geometry_part);

		match_assert(THIS_FILE, 268, rendered_geometry->implementation_index!=(byte)NONE);

		rendered_geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, rendered_geometry->implementation_index);
		rendered_geometry->vertex_shader_class = rasterizer_get_vertex_shader_class(rendered_geometry->pass_implementation->vertex_shader_index, section_info->geometry_classification_OLD,
			geometry_part_type_is_opaque(part->type) ? section_info->opaque_maximum_nodes_per_vertex : section_info->transparent_maximum_nodes_per_vertex);
		rendered_geometry->extern_info = visible_section->extern_info;
		success = success && rasterizer_vertex_shader_classification_exists(rendered_geometry->pass_implementation->vertex_shader_index, rendered_geometry->vertex_shader_class);

		if (layer_index == _render_layer_sh_prt)
		{
			success = TEST_BIT(visible_section->flags, _render_visible_section_prt_bit);
		}
	}

	return success;
}

void rasterizer_visible_section_part_render(
	long shader_index,
	short primitive_list_index,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long user_data,
	s_rendered_geometry const *rendered_geometry)
{
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	match_assert(THIS_FILE, 300, shader);

	short visible_index;
	short part_index;
	byte screen_pixels;

	part_index = user_data & 0xFF;
	visible_index = (user_data >> 8) & 0xFFFF;
	screen_pixels = (byte)(user_data >> 24);

	rasterizer_shader_signal_new_extern_shader(shader_index);
	if (layer_index == _render_layer_active_camo || layer_index == _render_layer_active_camo_stencil_modulate)
	{
		if (!TEST_BIT(shader->flags, _shader_no_active_camo_bit))
		{
			shader_index = global_rasterizer_data->default_shader.index;
			level_of_detail = 0;
		}
		else
		{
			match_vwarn(THIS_FILE, 324, false, "unreachable render shit");
		}
	}

	bool is_water = TEST_BIT(shader->flags, _shader_water_bit);
	bool hack_palette = false;
	s_render_visible_section const *visible_section = render_visible_geometry_get_section(visible_index);

	if (!TEST_BIT(visible_section->flags, _render_visible_section_sky_bit) || layer_index != _render_layer_fog)
	{
		geometry_section const *geometry_section = render_visible_geometry_get_geometry_section(visible_index, TEST_BIT(visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry_section->parts, part_index, geometry_part);

		rasterizer_shader_submit_prepare_offscreen_textures(shader_index, layer_index);
		rasterizer_visible_section_set_skinning(visible_section);
		rasterizer_visible_section_set_compression(visible_section, part);

		geometry_section_info const *section_info = render_visible_geometry_get_geometry_section_info(visible_index, TEST_BIT(visible_section->flags, _render_visible_section_instanced_geometry_bit));

		rasterizer_vertex_buffer *pca_weights_vb = NULL;
		if (layer_index == _render_layer_sh_prt && visible_section->geometry_index != NONE && !is_water)
		{
			render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, visible_section->geometry_index);
			if (render_model->prt_info.count > 0)
			{
				prt_info *info = TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, prt_info);
				long object_index = visible_section->extern_info->context;

				c_prt_manager::set_constant_registers_new(info, object_index, visible_section->region_index);
				pca_weights_vb = c_prt_manager::get_pca_weights_vb_new(info, object_index, visible_section->section_index);
			}
		}

		rasterizer_vertex_buffer *bucket_incident_vb = NULL;
		rasterizer_vertex_buffer *bucket_color_vb = NULL;
		if (layer_index == _render_layer_lightmap_indirect && visible_section->lighting_model != _lighting_model_dynamic && !is_water)
		{
			long bitmap_index = NONE;
			long palette_index = NONE;

			if (visible_section->lightmap_instance_index != k_render_visible_section_lightmap_instance_none)
			{
				if (visible_section->geometry_index != NONE)
				{
					if (visible_section->lighting_model != _lighting_model_light_probe)
					{
						structure_lightmap *lightmap = global_structure_lightmap_get();
						structure_lightmap_group const *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

						bucket_incident_vb = structure_lightmap_group_get_bucket_incident_vb(group, visible_section->lightmap_instance_index, false, visible_section->section_index);
						bucket_color_vb = structure_lightmap_group_get_bucket_color_vb(group, visible_section->lightmap_instance_index, false, visible_section->section_index);
						palette_index = NONE;
						bitmap_index = NONE;
					}
				}
				else
				{
					structure_lightmap *lightmap = global_structure_lightmap_get();
					structure_lightmap_group const *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

					bucket_incident_vb = structure_lightmap_group_get_bucket_incident_vb(group, visible_section->lightmap_instance_index, true, NONE);
					bucket_color_vb = structure_lightmap_group_get_bucket_color_vb(group, visible_section->lightmap_instance_index, true, NONE);

					lightmap_geometry_render_info const *render_info = TAG_BLOCK_GET_ELEMENT(&group->instance_render_infos, visible_section->lightmap_instance_index, lightmap_geometry_render_info);
					palette_index = render_info->palette_index;
					bitmap_index = render_info->bitmap_index;
				}
			}
			else
			{
				if (visible_section->geometry_index != NONE)
				{
				}
				else
				{
					structure_lightmap *lightmap = global_structure_lightmap_get();
					structure_lightmap_group const *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
					lightmap_geometry_render_info const *render_info = TAG_BLOCK_GET_ELEMENT(&group->cluster_render_infos, visible_section->section_index, lightmap_geometry_render_info);

					palette_index = render_info->palette_index;
					bitmap_index = render_info->bitmap_index;
				}
			}

			if (palette_index != NONE)
			{
				rasterizer_set_hack_palette(k_hack_palette_texture_stage, palette_index);
				hack_palette = true;
			}
			global_rasterizer_state.lightmap_bitmap_index = bitmap_index;
		}

		sse_prefetch(section_info);
		sse_prefetch(geometry_section);
		sse_prefetch(part);
		sse_prefetch(pca_weights_vb);
		sse_prefetch(bucket_incident_vb);
		sse_prefetch(bucket_color_vb);

		if (is_water)
		{
			s_shader_postprocess_definition_new const *postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);
			for (long bitmap_index = 0; bitmap_index < postprocess->bitmaps.count; bitmap_index++)
			{
				s_shader_postprocess_bitmap_new const *bitmap = postprocess->get_bitmap(bitmap_index);
				if (bitmap->bitmap_group_index != NONE)
				{
					::bitmap_group const *bitmap_group = (::bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap->bitmap_group_index);
					for (long group_bitmap_index = 0; group_bitmap_index < bitmap_group->bitmaps.count; group_bitmap_index++)
					{
						bitmap_data *data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 500, bitmap_group)->bitmaps, group_bitmap_index, bitmap_data);
						if (data)
						{
							texture_cache_bitmap_high_resolution_important_precache(data);
						}
					}
				}
			}

			bool refraction = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 509, rendered_geometry->pass_implementation->required_texture_externs), _shader_pass_implementation_refraction_bit);
			if (refraction)
			{
				c_water_renderer::render_refraction();
			}
		}

		bool streams_valid = rasterizer_set_vertex_shader_and_streams(rendered_geometry->pass_implementation->vertex_shader_index, section_info, geometry_section, part,
			pca_weights_vb, bucket_incident_vb, bucket_color_vb);
		if (streams_valid)
		{
			rasterizer_visible_section_submit_shader(visible_index, part, shader_index, level_of_detail, layer_index, pass_index, rendered_geometry->implementation_index, screen_pixels);
			rasterizer_visible_section_extra_state_begin(visible_index, layer_index, is_water, hack_palette);

			bool strip = TEST_BIT(visible_section->flags, _render_visible_section_is_strip_bit);
			strip = strip && !TEST_BIT(part->flags, _geometry_part_no_strips_bit);
			bool subparts = TEST_BIT(visible_section->flags, _render_visible_section_has_subpart_visibilty_bit) && visible_section->subpart_visible_bitvector && geometry_section->subparts.count;
			long index_count;
			long min_vertex = geometry_section->index_buffer->part_ranges[part_index].first_vertex_index;
			long max_vertex = geometry_section->index_buffer->part_ranges[part_index].last_vertex_index;

			index_count = rasterizer_visible_section_submit_indices(geometry_section, part, shader_index, strip, min_vertex, max_vertex, subparts, visible_section->subpart_visible_bitvector);

			rasterizer_visible_section_update_profiling(layer_index, visible_section, index_count);
			rasterizer_visible_section_extra_state_end(layer_index, visible_index, hack_palette);
		}
		else
		{
			static bool error_enabled = true;
			static long error_countdown = 8000;

			if (error_enabled)
			{
				char const *name = visible_section->geometry_index != NONE ? tag_name_strip_path(tag_get_name(visible_section->geometry_index)) : NULL;

				error_enabled = false;
				error(_error_silent, "%s cannot set vertex streams. Is it a PRT-lightmap object with no lightmaps? Not rendering.", name);
				error_countdown = 1000;
			}
			else if (error_countdown-- == 0)
			{
				error_enabled = true;
			}
		}
	}
}

static void rasterizer_visible_section_extra_state_begin(
	long array_index,
	long layer_index,
	bool water,
	bool hack_palette)
{
	s_render_visible_section const *section = render_visible_geometry_get_section(array_index);

	if (section->alpha != 255)
	{
		rasterizer_submit_stipple(section->alpha / 255.0f);
	}

	if (TEST_BIT(section->flags, _render_visible_section_first_person_scale_hack_bit))
	{
		rasterizer_setup_viewproj_xform(true, true, NULL, NULL);
	}

	if (layer_index == _render_layer_texaccum || layer_index == _render_layer_lightmap_indirect)
	{
		if (global_rasterizer_state.rendering_active_camo)
		{
			rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
		}
		else if (TEST_BIT(section->flags, _render_visible_section_sky_bit))
		{
			rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
		}
	}

	if (water && global_structure_bsp_get()->water_definitions.count > 0)
	{
		s_water_definition const *water_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->water_definitions, 0, s_water_definition);
		c_water_renderer::set_water_shader_constants(water_definition);
	}

	if (hack_palette && lightmap_pointsample)
	{
		rasterizer_submit_sampler_state(k_hack_palette_texture_stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(k_hack_palette_texture_stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	}
}

static void rasterizer_visible_section_extra_state_end(
	long layer_index,
	long array_index,
	bool hack_palette)
{
	s_render_visible_section const *section = render_visible_geometry_get_section(array_index);

	if (section->alpha != 255)
	{
		rasterizer_submit_stipple(1.0f);
	}

	if (TEST_BIT(section->flags, _render_visible_section_first_person_scale_hack_bit))
	{
		rasterizer_setup_viewproj_xform(false, true, NULL, NULL);
	}

	if (layer_index == _render_layer_texaccum || layer_index == _render_layer_lightmap_indirect)
	{
		if (TEST_BIT(section->flags, _render_visible_section_sky_bit) || global_rasterizer_state.rendering_active_camo || global_rasterizer_state.first_person)
		{
			rasterizer_set_stencil_mode(_rasterizer_stencil_mode_world);
		}
	}

	if (hack_palette && lightmap_pointsample)
	{
		rasterizer_submit_sampler_state(k_hack_palette_texture_stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(k_hack_palette_texture_stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	}
}

static void rasterizer_visible_section_set_compression(
	s_render_visible_section const *visible_section,
	geometry_part const *part)
{
	long render_model_index = visible_section->geometry_index;

	if (render_model_index != NONE)
	{
		render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
		render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, visible_section->section_index, render_model_section);

		if (render_model->compression_info.count > 0)
		{
			geometry_compression_info const *compression_info = TAG_BLOCK_GET_ELEMENT(&render_model->compression_info, 0, geometry_compression_info);
			match_assert(THIS_FILE, 699, section);

			unsigned long compression_flags = section->section_info.geometry_compression_flags;

			if (geometry_part_type_is_transparent(part->type))
			{
				compression_flags |= FLAG(_geometry_compression_position_bit);
			}
			rasterizer_submit_geometry_decompression(compression_flags, compression_info);
		}
		else
		{
			rasterizer_submit_geometry_decompression(0, NULL);
		}
	}
	else
	{
		rasterizer_submit_geometry_decompression(0, NULL);
	}
}

static void rasterizer_visible_section_set_skinning(
	s_render_visible_section const *section)
{
	if (section->world_transform)
	{
		s_model_skinning_matrix skinning_matrix;

		real_matrix4x3_to_s_model_skinning_matrix(&skinning_matrix, section->world_transform);
		rasterizer_set_rigid_node_matrix(&skinning_matrix);
	}
	else if (section->skinning_memory_index != NONE)
	{
		s_model_skinning_matrix const *node_matrix = NULL;
		s_model_skinning const *model_skinning = (s_model_skinning const *)rasterizer_memory_get(section->skinning_memory_index);
		byte const *prefetch_address = (byte const *)model_skinning;
		long skinning_size = render_model_get_skinning_size_in_bytes(model_skinning->base_node_matrix_count);
		long cache_line_count = skinning_size / k_cache_line_size;

		while (cache_line_count-- > 0)
		{
			sse_prefetch(prefetch_address);
			prefetch_address += k_cache_line_size;
		}

		if (section->geometry_classification == _geometry_classification_rigid)
		{
			long node_index = render_model_get_rigid_node_index(section->geometry_index, section->section_index);
			if (node_index != NONE)
			{
				s_model_skinning const *skinning_data = (s_model_skinning const *)rasterizer_memory_get(section->skinning_memory_index);
				if (skinning_data->regions[section->region_index].matrix_count == 1)
				{
					node_matrix = model_skinning_get_rigid_region_matrix(skinning_data, section->region_index);
				}
				else
				{
					node_matrix = model_skinning_get_node_matrix(skinning_data, node_index, NULL);
				}
			}
		}

		if (node_matrix)
		{
			rasterizer_set_rigid_node_matrix(node_matrix);
		}
		else
		{
			rasterizer_set_model_skinning_new(section->skinning_memory_index, section->region_index);
		}
	}
}

static void real_matrix4x3_to_s_model_skinning_matrix(
	s_model_skinning_matrix *skinning_matrix,
	real_matrix4x3 const *matrix)
{
	skinning_matrix->x.i = matrix->forward.i;
	skinning_matrix->x.j = matrix->left.i;
	skinning_matrix->x.k = matrix->up.i;
	skinning_matrix->x.l = matrix->position.x;
	skinning_matrix->y.i = matrix->forward.j;
	skinning_matrix->y.j = matrix->left.j;
	skinning_matrix->y.k = matrix->up.j;
	skinning_matrix->y.l = matrix->position.y;
	skinning_matrix->z.i = matrix->forward.k;
	skinning_matrix->z.j = matrix->left.k;
	skinning_matrix->z.k = matrix->up.k;
	skinning_matrix->z.l = matrix->position.z;
}

static void rasterizer_visible_section_submit_shader(
	long array_index,
	geometry_part const *part,
	long shader_index,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long implementation_index,
	byte screen_pixels_div_4)
{
	s_render_visible_section const *section = render_visible_geometry_get_section(array_index);
	real lod_screen_pixels = render_submit_calculate_lod_screen_pixels(screen_pixels_div_4, part->lod_mipmap_magic_number);

	rasterizer_shader_signal_new_extern_info(section->extern_info);
	rasterizer_shader_submit(shader_index, level_of_detail, layer_index, pass_index, implementation_index, lod_screen_pixels);
}

/* Since 2004 the visibility of subparts makes no difference any more. */
static long rasterizer_visible_section_submit_indices(
	geometry_section const *section,
	geometry_part const *part,
	long shader_index,
	bool strips,
	long min_vertex,
	long max_vertex,
	bool subparts,
	unsigned long *subpart_bitvector)
{
	long index_count = 0;

	index_count = part->indices_length;
	rasterizer_submit_indices(strips ? D3DPT_TRIANGLESTRIP : D3DPT_TRIANGLELIST,
		section->index_buffer->hardware_index_buffer, part->indices_start_index, part->indices_length, min_vertex, max_vertex, shader_index);

	return index_count;
}

static rasterizer_vertex_buffer *structure_lightmap_group_get_bucket_incident_vb(
	structure_lightmap_group const *group,
	long index,
	bool instance,
	long section_index)
{
	rasterizer_vertex_buffer *vb = NULL;
	lightmap_bucket_reference const *bucket_reference = NULL;
	long offset = 0;

	if (instance)
	{
		match_assert(THIS_FILE, 896, index >=0 && index < group->instance_bucket_references.count);
		bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->instance_bucket_references, index, lightmap_bucket_reference);

		word const *vert_offset = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, 0, word);
		match_assert(THIS_FILE, 899, vert_offset);
		offset = *vert_offset * 12;
	}
	else
	{
		match_assert(THIS_FILE, 904, index >=0 && index < group->scenery_object_bucket_references.count);
		bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->scenery_object_bucket_references, index, lightmap_bucket_reference);

		word const *vert_offset = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, section_index, word);
		match_assert(THIS_FILE, 907, vert_offset);
		offset = *vert_offset * 12;
	}

	if (bucket_reference)
	{
		lightmap_vertex_buffer_bucket const *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_reference->bucket_index, lightmap_vertex_buffer_bucket);
		match_assert(THIS_FILE, 914, bucket);

		if (TEST_BIT(bucket->flags, _structure_lightmap_geometry_bucket_incident_direction_bit))
		{
			if (bucket->bucket_data.count == 0)
			{
			}
			else
			{
				lightmap_vertex_buffer_bucket_cache_data const *bucket_data = TAG_BLOCK_GET_ELEMENT(&bucket->bucket_data, 0, lightmap_vertex_buffer_bucket_cache_data);

				vb = TAG_BLOCK_GET_ELEMENT(&bucket_data->vertex_buffers, _lightmap_vertex_buffer_incident_radiosity, rasterizer_vertex_buffer);
				match_assert(THIS_FILE, 927, (offset % 4) == 0);
				match_assert(THIS_FILE, 928, vb);
				vb->actual_vertex_offset_bytes = offset;
				vb->default_vertex_offset_bytes = offset;
			}
		}
	}

	return vb;
}

static rasterizer_vertex_buffer *structure_lightmap_group_get_bucket_color_vb(
	structure_lightmap_group const *group,
	long index,
	bool instance,
	long section_index)
{
	rasterizer_vertex_buffer *vertex_buffer = NULL;
	lightmap_bucket_reference const *bucket_reference = NULL;
	long byte_offset = 0;
	word const *section_vertex_offset;

	if (instance)
	{
		match_assert(THIS_FILE, 952, index >=0 && index < group->instance_bucket_references.count);
		bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->instance_bucket_references, index, lightmap_bucket_reference);
		section_vertex_offset = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, 0, word);
	}
	else
	{
		match_assert(THIS_FILE, 958, index >=0 && index < group->scenery_object_bucket_references.count);
		bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->scenery_object_bucket_references, index, lightmap_bucket_reference);
		section_vertex_offset = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, section_index, word);
	}

	if (bucket_reference)
	{
		lightmap_vertex_buffer_bucket const *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_reference->bucket_index, lightmap_vertex_buffer_bucket);
		match_assert(THIS_FILE, 966, bucket);

		if (TEST_BIT(bucket->flags, _structure_lightmap_geometry_bucket_color_bit))
		{
			if (bucket->bucket_data.count == 0)
			{
				error(_error_silent, "zero-size cache_data processing lightmap");
			}
			else
			{
				lightmap_vertex_buffer_bucket_cache_data const *bucket_data = TAG_BLOCK_GET_ELEMENT(&bucket->bucket_data, 0, lightmap_vertex_buffer_bucket_cache_data);

				vertex_buffer = TAG_BLOCK_GET_ELEMENT(&bucket_data->vertex_buffers, _lightmap_vertex_buffer_color, rasterizer_vertex_buffer);

				rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(vertex_buffer->type);
				long stride = rasterizer_vertex_get_stride_from_format(declaration->register_mappings[0].format);

				byte_offset = *section_vertex_offset * stride;
				vertex_buffer->actual_vertex_offset_bytes = byte_offset;
				vertex_buffer->default_vertex_offset_bytes = byte_offset;
			}
		}
	}

	return vertex_buffer;
}

static void rasterizer_visible_section_update_profiling(
	long layer_index,
	s_render_visible_section const *section,
	long index_count)
{
	bool is_object = section->geometry_index != NONE;
	bool is_instance = TEST_BIT(section->flags, _render_visible_section_instanced_geometry_bit);
	long submit_geometry_type;
	long list_index = _render_submit_profile_type_visible;

	if (is_object)
	{
		submit_geometry_type = _render_submit_geometry_type_models;
	}
	else if (is_instance)
	{
		submit_geometry_type = _render_submit_geometry_type_instances;
	}
	else
	{
		submit_geometry_type = _render_submit_geometry_type_environment;
	}

	if (layer_index >= _render_layer_stencil_shadows && layer_index <= _render_layer_shadow_buffer_apply)
	{
		list_index = _render_submit_profile_type_shadowing;
	}
	else if (layer_index >= _render_layer_lightaccum_diffuse && layer_index <= _render_layer_lightaccum_albedo)
	{
		list_index = _render_submit_profile_type_lit;
	}

	render_submit_profile_increment(list_index, submit_geometry_type, _render_submit_attribute_calls);
	render_submit_profile_add(list_index, submit_geometry_type, _render_submit_attribute_indices, index_count);
}
