/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_sky.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_sky.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_sky.cpp"

/* ---------- globals */

static struct
{
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_MODEL];
} render_sky_globals;

/* ---------- code */

void render_sky_prepare_for_window(void)
{
	match_assert(THIS_FILE, 47, !render.visible_sky_model || scenario_get_sky(render.visible_sky_index));

	if (render_sky_enabled && render.visible_sky_model)
	{
		sky *sky_definition = scenario_get_sky(render.visible_sky_index);
		render_model_definition const *sky_model = render_model_definition_get(sky_definition->model.index);
		real_orientation node_orientations[MAXIMUM_NODES_PER_MODEL];

		model_get_node_orientations(sky_model, node_orientations);
		model_node_matrices_from_orientations(sky_model, render_sky_globals.node_matrices, node_orientations, global_origin3d, global_forward3d, global_up3d);
	}
}

void render_sky_submit_lens_flares(void)
{
	if (render_sky_enabled && render.visible_sky_model)
	{
		sky *sky = scenario_get_sky(render.visible_sky_index);
		long light_index;

		for (light_index = 0; light_index < sky->lights.count; light_index++)
		{
			sky_light *light = TAG_BLOCK_GET_ELEMENT(&sky->lights, light_index, sky_light);

			if (light_index >= MAXIMUM_LENS_FLARES_PER_SKY)
			{
				static bool warn_about_lens_flares = true;

				error(_error_silent, "### WARNING sky exceeded MAXIMUM_LENS_FLARES_PER_SKY (%d)", MAXIMUM_LENS_FLARES_PER_SKY);
				warn_about_lens_flares = false;
				break;
			}

			if (light->lens_flare.index != NONE)
			{
				real_vector3d offset_vector;
				object_marker marker;
				bool valid = true;

				if (strlen(light->lens_flare_marker_name))
				{
					if (render_model_get_markers_by_string(sky->model.index, light->lens_flare_marker_name, NULL, NULL, NONE, render_sky_globals.node_matrices, false, &marker, 1))
					{
						vector_from_points3d(&render.camera.position, &marker.matrix.position, &offset_vector);
						normalize3d(&offset_vector);
					}
					else
					{
						valid = false;
					}
				}
				else
				{
					vector3d_from_euler_angles2d(&offset_vector, &light->radiosity.direction);
				}

				if (valid)
				{
					rasterizer_lens_flare_submit_parameters parameters;

					point_from_line3d(&render.camera.position, &offset_vector, 1023.875f, &marker.matrix.position);
					negate_vector3d(&offset_vector, &marker.matrix.forward);
					perpendicular3d(&marker.matrix.forward, &marker.matrix.up);
					normalize3d(&marker.matrix.up);

					parameters.compressed_light_color = real_a_rgb_color_to_pixel32(1.0f, global_real_rgb_white);
					parameters.compressed_light_scale = compress_real_to_int8_clamp(1.0f);
					parameters.definition = (lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, light->lens_flare.index);
					parameters.position = marker.matrix.position;
					parameters.compressed_direction = compress_real_vector3d_to_int32_clamp(&marker.matrix.forward);
					parameters.compressed_up = compress_real_vector3d_to_int32_clamp(&marker.matrix.up);

					match_assert(THIS_FILE, 163, (render.player_window_index>=0) && (render.player_window_index<MAXIMUM_PLAYER_WINDOWS));

					parameters.compressed_window_index = (byte)render.player_window_index;
					parameters.light_index = NONE;
					parameters.light_identifier = NONE;
					parameters.lens_flare_index = (short)light_index;
					rasterizer_lens_flare_submit(&parameters);
				}
			}
		}
	}
}

void render_sky(void)
{
	static profile_section profile_section_render_sky = { "render_sky", NONE, true };

	profile_enter(profile_section_render_sky);
	rasterizer_profile_begin(_rasterizer_profile_sky);
	rasterizer_profile_insert_section_begin("sky", global_real_argb_yellow);

	match_assert(THIS_FILE, 184, !render.visible_sky_model || scenario_get_sky(render.visible_sky_index));

	if (render_sky_enabled && render.visible_sky_model)
	{
		sky *sky = scenario_get_sky(render.visible_sky_index);
		render_model_definition const *sky_model = render_model_definition_get(sky->model.index);
		real shader_values[MAXIMUM_SHADER_FUNCTIONS_PER_SKY];
		real_matrix4x3 scaled_node_matrices[MAXIMUM_NODES_PER_MODEL];

		for (long shader_function_index = 0; shader_function_index < sky->shader_functions.count; shader_function_index++)
		{
			sky_shader_function *shader_function = TAG_BLOCK_GET_ELEMENT(&sky->shader_functions, shader_function_index, sky_shader_function);

			shader_function = shader_function;
			shader_values[shader_function_index] = 1.0f;
		}

		{
			real_matrix4x3 sky_scale_matrix;

			sky_scale_matrix = *global_identity4x3;
			sky_scale_matrix.scale = sky->model_scale;
			sky_scale_matrix.position.x = sky->movement_scale * render.camera.position.x;
			sky_scale_matrix.position.y = sky->movement_scale * render.camera.position.y;
			sky_scale_matrix.position.z = sky->movement_scale * render.camera.position.z;

			for (long node_index = 0; node_index < sky_model->nodes.count; node_index++)
			{
				matrix4x3_multiply(&sky_scale_matrix, &render_sky_globals.node_matrices[node_index], &scaled_node_matrices[node_index]);
			}
		}

		if (render_old_rasterizer)
		{
			rasterizer_pass_begin(_render_layer_transparent);
			rasterizer_sky_draw(sky->model.index, scaled_node_matrices);
			rasterizer_pass_end();
			rasterizer_transparent_geometry_draw_unsorted(false);
			rasterizer_transparent_geometry_end();
			rasterizer_transparent_geometry_begin();
		}
#ifdef _XBOX
		else
		{
			rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_sky_draw(sky->model.index, scaled_node_matrices);
		}
#endif // _XBOX
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_sky);
	profile_exit(profile_section_render_sky);
}
