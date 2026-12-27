/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_sky.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_objects.h"
#include "render/render_submit.h"
#include "render/shader_extern_info.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- public code */

/* The parts that are not transparent are not drawn: every part of a sky is expected to have a shader of the transparent layer. */
void rasterizer_sky_draw(long render_model_index, real_matrix4x3 const *node_matrices)
{
	render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	byte region_section_indices[MAXIMUM_REGIONS_PER_MODEL];
	bool success = true;
	shader_extern_info info;

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_CLIPPING, TRUE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);

	initialize_default_shader_extern_info(&info);
	render_model_compute_region_section_indices(NONE, render_model_index, _geometry_detail_super_high, region_section_indices, NUMBEROF(region_section_indices));
	success = render_model_load(render_model_index, region_section_indices);

	if (success)
	{
		long skinning_matrix_count;

		info.skinning_memory_index = render_model_allocate_and_fill_skinning_matrices(render_model_index, region_section_indices, _geometry_detail_super_high, node_matrices, &skinning_matrix_count, 0);
		success = info.skinning_memory_index != NONE;
	}

	if (success)
	{
		global_rasterizer_state.model_skinning = (s_model_skinning const *)rasterizer_memory_get(info.skinning_memory_index);
		rasterizer_shader_signal_new_extern_info(&info);
		render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_sky, _render_submit_attribute_count);

		for (long region_index = 0; region_index < render_model->regions.count; region_index++)
		{
			long section_index = region_section_indices[region_index];

			if (section_index != UNSIGNED_CHAR_MAX)
			{
				render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

				if (section->section_info.total_vertex_count > 0 && section->section_info.total_triangle_count > 0 && section->section_info.total_part_count > 0)
				{
					render_model_section_data const *geometry_data = render_model_section_get_cached_section_data(section);
					long part_index;

					if (section->rigid_node_index != NONE)
					{
						s_model_skinning_matrix const *node_matrix = model_skinning_get_node_matrix(global_rasterizer_state.model_skinning, section->rigid_node_index, NULL);
						s_model_skinning_matrix copy = *node_matrix;

						rasterizer_set_rigid_node_matrix(&copy);
					}
					else
					{
						rasterizer_set_model_skinning(region_index);
					}

					for (part_index = 0; part_index < geometry_data->section.parts.count; part_index++)
					{
						geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry_data->section.parts, part_index, geometry_part);

						if (part->material_index != NONE)
						{
							geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, part->material_index, geometry_material);

							if (geometry_part_type_is_renderable(part->type) && !geometry_part_type_is_shadow_only(part->type))
							{
								if (material->shader.index == NONE)
								{
									static bool warn_about_missing_shader = true;

									if (warn_about_missing_shader)
									{
										warn_about_missing_shader = false;
										error(_error_category_objects, _error_silent, "### WARNING sky missing shader for part index #%d", part_index);
									}

									continue;
								}

								s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
								s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);
								s_shader_template_postprocess_definition_new const *template_postprocess = TAG_BLOCK_GET_ELEMENT(&shader_template->postprocess_definition, 0, s_shader_template_postprocess_definition_new);
								s_shader_template_postprocess_level_of_detail_new const *template_lod = template_postprocess->get_level_of_detail(0);

								if (TEST_BIT(template_lod->available_layer_flags, _render_layer_transparent))
								{
									s_tag_block_index const *layer = template_postprocess->get_layer(template_lod->layers.start_index + _render_layer_transparent);

									render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_sky, _render_submit_attribute_primitives);

									for (long pass_index = 0; pass_index < layer->count; pass_index++)
									{
										bool pass_visible;

										if (!geometry_part_type_is_transparent(part->type))
										{
											pass_visible = false;
										}
										else
										{
											s_shader_template_postprocess_pass_new const *template_pass = template_postprocess->get_pass(layer->start_index + pass_index);
											s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, template_pass->pass.index);
											s_shader_pass_postprocess_definition_new const *pass_postprocess = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);
											s_shader_pass_postprocess_implementation_new const *shader_pass_implementation = pass_postprocess->get_implementation(0);

											pass_visible = rasterizer_set_vertex_shader_and_streams(shader_pass_implementation->vertex_shader_index, &section->section_info, &geometry_data->section, part, NULL, NULL, NULL);
										}

										if (pass_visible)
										{
											if (render_model->compression_info.count > 0)
											{
												geometry_compression_info const *compression_info = TAG_BLOCK_GET_ELEMENT(&render_model->compression_info, 0, geometry_compression_info);
												unsigned long compression_flags = section->section_info.geometry_compression_flags;

												rasterizer_submit_geometry_decompression(compression_flags, compression_info);
											}
											else
											{
												rasterizer_submit_geometry_decompression(0, NULL);
											}

											rasterizer_shader_submit(material->shader.index, 0, _render_layer_transparent, pass_index, 0, 1024.0f);
											rasterizer_solid_color_conspiracy();
											rasterizer_submit_indices(D3DPT_TRIANGLESTRIP,
												geometry_data->section.index_buffer->hardware_index_buffer, part->indices_start_index, part->indices_length,
												geometry_data->section.index_buffer->part_ranges[part_index].first_vertex_index, geometry_data->section.index_buffer->part_ranges[part_index].last_vertex_index, material->shader.index);
											render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_sky, _render_submit_attribute_calls);
											render_submit_profile_add(_render_submit_profile_type_visible, _render_submit_geometry_type_sky, _render_submit_attribute_indices, part->indices_length);
										}
									}
								}
							}
						}
					}
				}
			}
		}

		global_rasterizer_state.model_skinning = NULL;
	}

	rasterizer_submit_renderstate(D3DRS_CLIPPING, TRUE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, TRUE);
}
