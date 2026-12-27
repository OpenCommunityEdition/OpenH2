/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_models.h"
#include "rasterizer/rasterizer_sky.h"
#include "rasterizer/xbox/rasterizer_xbox_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_submit.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_setup.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include "cseries/cseries_platform.h"

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_sky.cpp"

/* ---------- public code */

void rasterizer_sky_draw(long render_model_index, real_matrix4x3 const *node_matrices)
{
#ifdef _XBOX
	render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	bool success = true;
	s_render_submission_parameters submission;
	s_rendered_model_info info;
	s_rasterizer_model model;

	if (global_scene_parameters.depth_range != _render_scene_depth_range_near)
	{
		D3DDevice::SetRenderState(D3DRS_DEPTHCLIPCONTROL, D3DDCC_CLAMP);
	}

	csmemset(&submission, 0, sizeof(submission));
	submission.object_index = NONE;
	submission.render_model_index = render_model_index;
	submission.node_matrices = node_matrices;

	csmemset(&info, 0, sizeof(info));
	info.object_index = NONE;
	info.level_of_detail = _geometry_detail_super_high;
	info.model_alpha = 1.0f;
	info.shadow_alpha = 1.0f;
	info.render_model_index = render_model_index;
	info.node_matrices = node_matrices;

	success = rasterizer_model_process(&submission, &info, false, &model);
	if (success)
	{
		global_rasterizer_state.model = &model;
		global_rasterizer_state.model_skinning = rasterizer_model_get_skinning(&model);
		global_rasterizer_state.object_name = "<sky>";
		global_rasterizer_state.object_index = NONE;

		if (render_old_rasterizer)
		{
			if (rasterizer_model_begin(render_model, false))
			{
				for (long region_index = 0; region_index < render_model->regions.count; region_index++)
				{
					rasterizer_model_section_draw(region_index, model.region_section_indices[region_index]);
				}
			}
			rasterizer_model_end();
		}
		else
		{
			render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_sky, _render_submit_attribute_count);

			for (long region_index = 0; region_index < render_model->regions.count; region_index++)
			{
				long section_index = model.region_section_indices[region_index];
				render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);

				if (section->section_info.total_vertex_count > 0 && section->section_info.total_triangle_count > 0 && section->section_info.total_part_count > 0)
				{
					render_model_section_data const *geometry_data = render_model_section_get_cached_section_data(section);
					long part_index;

					global_rasterizer_state.model_region_index = region_index;
					global_rasterizer_state.model_section_index = section_index;
					global_rasterizer_state.model_section = section;

					rasterizer_set_model_skinning(region_index);
					if (section->rigid_node_index != NONE)
					{
						s_model_skinning_matrix const *node_matrix = model_skinning_get_node_matrix(global_rasterizer_state.model_skinning, section->rigid_node_index, NULL);

						IDirect3DDevice8_SetVertexData4f(global_d3d_device, 12, node_matrix->x.i, node_matrix->x.j, node_matrix->x.k, node_matrix->x.l);
						IDirect3DDevice8_SetVertexData4f(global_d3d_device, 13, node_matrix->y.i, node_matrix->y.j, node_matrix->y.k, node_matrix->y.l);
						IDirect3DDevice8_SetVertexData4f(global_d3d_device, 14, node_matrix->z.i, node_matrix->z.j, node_matrix->z.k, node_matrix->z.l);
					}

					for (part_index = 0; part_index < geometry_data->geometry.parts.count; part_index++)
					{
						geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry_data->geometry.parts, part_index, geometry_part const);
						geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, part->material_index, geometry_material const);

						if (!geometry_part_type_is_shadow_only(part->type))
						{
							if (material->shader.index == NONE)
							{
								static bool warn_about_missing_shader = true;

								if (warn_about_missing_shader)
								{
									warn_about_missing_shader = false;
									error(_error_silent, "### WARNING model '%s' missing shader for part index #%d", global_rasterizer_state.object_name, part_index);
								}

								continue;
							}

							s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
							s_shader_postprocess_global_lighting_model const *light_model = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_global_lighting_model const);
							s_shader_postprocess_layer const *layer = TAG_BLOCK_GET_ELEMENT(&light_model->layers, _render_layer_transparent, s_shader_postprocess_layer const);

							render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_sky, _render_submit_attribute_primitives);

							for (long pass_index = 0; pass_index < layer->passes.count; pass_index++)
							{
								s_shader_setup_data shader_setup_data;

								if (!geometry_part_type_is_transparent(part->type))
								{
									match_vwarn(THIS_FILE, 183, false, "say whaaat?");
								}
								else
								{
									rasterizer_transparent_geometry_TIMBITS(&geometry_data->geometry, &section->section_info, part, NULL, material->shader.index, 0);
								}

								rasterizer_shader_submit_initialize();
								shader_setup(material->shader.index, 0, _render_layer_transparent, pass_index, 0, 0.0f, &shader_setup_data);
								rasterizer_shader_submit(&shader_setup_data);
								rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, TAG_BLOCK_GET_ELEMENT(&geometry_data->geometry.strip_indices, part->strip_start_index, word const), part->indices_length, material->shader.index);
								render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_sky, _render_submit_attribute_calls);
								render_submit_profile_add(_render_submit_profile_type_visible, _render_submit_geometry_type_sky, _render_submit_attribute_indices, part->indices_length);
							}
						}
					}
				}
			}
		}

		global_rasterizer_state.model = NULL;
		global_rasterizer_state.model_skinning = NULL;
		global_rasterizer_state.object_index = NONE;
		global_rasterizer_state.object_name = NULL;
	}

	if (global_scene_parameters.depth_range != _render_scene_depth_range_near)
	{
		D3DDevice::SetRenderState(D3DRS_DEPTHCLIPCONTROL, D3DDCC_CULLPRIMITIVE);
	}
#endif
}
