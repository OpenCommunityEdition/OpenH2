/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_screen_effect_definitions.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"

#include <malloc.h>

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_screen_effects.cpp"

enum
{
	k_screen_effect_input_count = 4,
	k_screen_effect_minimum_convolution_size = 64
};

/* ---------- types */

struct s_screen_effect_hardware_vertex
{
	real_vector4d position;
	real texcoords[12]; // pairs, the last two are not set
};

/* ---------- globals */

static real x_rasterizer_screen_effect_inputs[k_screen_effect_input_count];
static bool x_convolution_resolution_warning;

/* ---------- public code */

real rasterizer_screen_effect_get_input_value(long index)
{
	match_assert(THIS_FILE, 41, index>=0 && index<NUMBEROF(x_rasterizer_screen_effect_inputs));

	return x_rasterizer_screen_effect_inputs[index];
}

long rasterizer_screen_effect_draw(long shader_index, real const input_values[], long width, long height, s_rasterizer_screen_effect_vertex const *mesh_vertices)
{
	long target = _rasterizer_target_render_primary;

	csmemcpy(x_rasterizer_screen_effect_inputs, input_values, sizeof(x_rasterizer_screen_effect_inputs));
	match_assert(THIS_FILE, 57, mesh_vertices);

	if (shader_index != NONE &&
		render.camera.viewport_bounds.x0 < render.camera.viewport_bounds.x1 &&
		render.camera.viewport_bounds.y0 < render.camera.viewport_bounds.y1 &&
		global_rasterizer_state.rasterizer_target == _rasterizer_target_render_primary)
	{
		long const render_layer = _render_layer_transparent;
		s_rasterizer_screen_effect_definition const *definition = (s_rasterizer_screen_effect_definition const *)tag_get(SCREEN_EFFECT_DEFINITION_TAG, shader_index);
		real_rectangle2d viewport_bounds;
		long shader_pass_count = shader_get_pass_count(definition->shader.index, 0, render_layer);

		viewport_bounds.x0 = (real)render.camera.viewport_bounds.x0;
		viewport_bounds.y0 = (real)render.camera.viewport_bounds.y0;
		viewport_bounds.x1 = (real)render.camera.viewport_bounds.x1;
		viewport_bounds.y1 = (real)render.camera.viewport_bounds.y1;

		for (long effect_pass_index = 0; effect_pass_index < definition->passes.count; effect_pass_index++)
		{
			s_rasterizer_screen_effect_pass_reference const *pass = TAG_BLOCK_GET_ELEMENT(&definition->passes, effect_pass_index, s_rasterizer_screen_effect_pass_reference const);
			long shader_pass_index = effect_pass_index;
			long implementation_index = 0;

			if (pass->shader_pass_index != NONE)
			{
				shader_pass_index = pass->shader_pass_index;
			}

			if (input_values[0] == 0.0f)
			{
				if (input_values[1] == 0.0f)
				{
					implementation_index = pass->primary_off_secondary_off_implementation_index;
				}
				else
				{
					implementation_index = pass->primary_off_secondary_on_implementation_index;
				}
			}
			else
			{
				if (input_values[1] == 0.0f)
				{
					implementation_index = pass->primary_on_secondary_off_implementation_index;
				}
				else
				{
					implementation_index = pass->primary_on_secondary_on_implementation_index;
				}
			}

			if (IN_RANGE(shader_pass_index, 0, shader_pass_count - 1) && implementation_index != NONE)
			{
				bool rendered = false;

				switch (pass->target)
				{
				case _screen_effect_target_framebuffer:
					target = _rasterizer_target_convolution2;
					break;
				case _screen_effect_target_texaccum:
					target = _rasterizer_target_texture_accumulate;
					break;
				case _screen_effect_target_copy_framebuffer_to_texaccum:
					target = NONE;
					break;
				default:
					match_unreachable(THIS_FILE, 130);
					break;
				}

				if (target == NONE)
				{
					rendered = false;
					global_d3d_device->StretchRect(rasterizer_get_target_surface((short)global_rasterizer_state.rasterizer_target, 0), NULL,
						rasterizer_target_get_d3d_surface(_rasterizer_target_texture_accumulate), NULL, D3DTEXF_NONE);
					target = _rasterizer_target_texture_accumulate;
				}
				else
				{
					rendered = rasterizer_shader_submit_and_render_to_target(definition->shader.index, render_layer, shader_pass_index, implementation_index, target, false);
					rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_transformed_5_texcoords);
					rasterizer_submit_stream_and_declaration_flush();
				}

				if (rendered)
				{
					s_rasterizer_screen_effect_texcoord_generation_advanced_control const *texcoord_offsets = NULL;
					long strip_index;
					s_screen_effect_hardware_vertex *vertices;

					match_vassert(THIS_FILE, 159, width > 0 && width < LONG_MAX / (sizeof(s_screen_effect_hardware_vertex) * 2), "arithmetic overflow");
					vertices = (s_screen_effect_hardware_vertex *)_alloca(width * sizeof(s_screen_effect_hardware_vertex) * 2);

					if (pass->texcoord_offsets.count > 0)
					{
						texcoord_offsets = TAG_BLOCK_GET_ELEMENT(&pass->texcoord_offsets, 0, s_rasterizer_screen_effect_texcoord_generation_advanced_control const);
					}

					for (strip_index = 0; strip_index < height - 1; strip_index++)
					{
						long vertex_count = 0;

						for (long column_number = 0; column_number < width; column_number++)
						{
							for (long row_offset = 0; row_offset <= 1; row_offset++)
							{
								s_rasterizer_screen_effect_vertex const *source_vertex = &mesh_vertices[(strip_index + row_offset) * width + column_number];

								for (long texcoord_index = 0; texcoord_index < k_screen_effect_texture_stage_count; texcoord_index++)
								{
									real_vector4d texcoord;

									texcoord.i = 0.0f;
									texcoord.j = 0.0f;
									texcoord.k = 0.0f;
									texcoord.l = 1.0f;
									switch (pass->texcoord_generation[texcoord_index])
									{
									case _screen_effect_texcoord_default:
										texcoord.i = source_vertex->texcoord.x;
										texcoord.j = source_vertex->texcoord.y;
										break;
									case _screen_effect_texcoord_viewport_normalized:
										texcoord.i = source_vertex->position.x * 0.5f + 0.5f;
										texcoord.j = -source_vertex->position.y * 0.5f + 0.5f;
										break;
									case _screen_effect_texcoord_viewport_relative:
										texcoord.i = source_vertex->position.x - viewport_bounds.x0;
										texcoord.j = source_vertex->position.y - viewport_bounds.y0;
										break;
									case _screen_effect_texcoord_framebuffer_relative:
										texcoord.i = (source_vertex->position.x + 1.0f) / 2.0f;
										texcoord.j = (-source_vertex->position.y + 1.0f) / 2.0f;
										break;
									case _screen_effect_texcoord_zero:
										texcoord = *global_zero_vector4d;
										break;
									default:
										match_unreachable(THIS_FILE, 207);
#ifdef TAG_BUILD
										break;
#endif
									}

									if (texcoord_offsets != NULL)
									{
										add_vectors4d(&texcoord_offsets->offsets[texcoord_index], &texcoord, &texcoord);
#ifdef TAG_BUILD
										if (TEST_BIT(texcoord_offsets->flags[texcoord_index], _screen_effect_texcoord_scaled_by_z_far_bit))
#else
										bool scale_by_z_far = TEST_BIT(texcoord_offsets->flags[texcoord_index], _screen_effect_texcoord_scaled_by_z_far_bit);
										if (scale_by_z_far)
#endif
										{
											texcoord.i *= render.camera.z_far;
											texcoord.j *= render.camera.z_far;
										}
									}

									real *vertex_texcoord = &vertices[vertex_count].texcoords[texcoord_index * 2];

									vertex_texcoord[0] = texcoord.i;
									vertex_texcoord[1] = texcoord.j;
								}

								real z = 0.0f;
								real w = 1.0f;
								real_point2d position;

								position.x = 0.0f;
								position.y = 0.0f;
								switch (pass->target)
								{
								case _screen_effect_target_framebuffer:
									position = source_vertex->position;
									break;
								case _screen_effect_target_texaccum:
									position.x = source_vertex->position.x - viewport_bounds.x0;
									position.y = source_vertex->position.y - viewport_bounds.y0;
									break;
								default:
									match_unreachable(THIS_FILE, 248);
									break;
								}

								vertices[vertex_count].position.i = position.x;
								vertices[vertex_count].position.j = position.y;
								vertices[vertex_count].position.k = z;
								vertices[vertex_count].position.l = w;
								vertex_count++;
							}
						}

						rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
						rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
						rasterizer_submit_renderstate(D3DRS_ZENABLE, false);
						rasterizer_submit_render_target((void const *)NONE, NULL, true);
						rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
						rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, false);
						rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, vertex_count - 2, vertices, sizeof(s_screen_effect_hardware_vertex));
					}
				}

				for (long convolution_index = 0; convolution_index < pass->convolutions.count; convolution_index++)
				{
					s_rasterizer_screen_effect_convolution const *convolution = TAG_BLOCK_GET_ELEMENT(&pass->convolutions, convolution_index, s_rasterizer_screen_effect_convolution const);
					long scratch_target = NONE;
					long temporary_target = NONE;
					long output_target = target;

					if (convolution_index == 0)
					{
						scratch_target = _rasterizer_target_convolution0;
						temporary_target = _rasterizer_target_convolution1;
					}
					else if (convolution_index == 1)
					{
						scratch_target = _rasterizer_target_active_camo;
						if (global_rasterizer_state.convolution_targets[0] == _rasterizer_target_convolution0)
						{
							temporary_target = _rasterizer_target_convolution1;
						}
						else
						{
							temporary_target = _rasterizer_target_convolution0;
						}
					}
					else
					{
						match_unreachable(THIS_FILE, 308);
					}

					if ((!TEST_BIT(convolution->flags, _screen_effect_convolution_only_when_primary_active_bit) || input_values[0] != 0.0f) &&
						(!TEST_BIT(convolution->flags, _screen_effect_convolution_only_when_secondary_active_bit) || input_values[1] != 0.0f))
					{
						long source_target_size_x = 0;
						long source_target_size_y = 0;
						long resized_width = 0;
						long resized_height = 0;

						rasterizer_target_get_resolution(target, &source_target_size_x, &source_target_size_y);
						resized_width = (long)MAX((real)source_target_size_x * convolution->resolution_scale, (real)k_screen_effect_minimum_convolution_size);
						resized_height = (long)MAX((real)source_target_size_y * convolution->resolution_scale, (real)k_screen_effect_minimum_convolution_size);

						long const maximum_pixels = 320 * 240;
						if (resized_width * resized_height > maximum_pixels)
						{
							real scale = square_root((real)maximum_pixels / (real)(source_target_size_x * source_target_size_y));

							resized_width = (long)((real)source_target_size_x * scale);
							resized_height = (long)((real)source_target_size_y * scale);
							if (resized_width < k_screen_effect_minimum_convolution_size || resized_height < k_screen_effect_minimum_convolution_size)
							{
								if (!x_convolution_resolution_warning)
								{
									error(_error_silent, "### WARNING screen effect \"%s\" pass #%d tried to set convolution#d to %dx%d pixels! (source was %dx%d)",
										tag_get_name(shader_index), effect_pass_index, resized_width, resized_height, source_target_size_x, source_target_size_y);
									x_convolution_resolution_warning = true;
								}
								resized_width = k_screen_effect_minimum_convolution_size;
								resized_height = k_screen_effect_minimum_convolution_size;
							}
						}

						if (TEST_BIT(convolution->flags, _screen_effect_convolution_zoom_bit))
						{
							output_target = rasterizer_supazoom(convolution->convolution_amount, convolution->filter_scale, convolution->zoom_falloff_radius, convolution->zoom_cutoff_radius,
								target, scratch_target, temporary_target, NONE, true, false, 0.0f);
						}
						else
						{
							output_target = rasterizer_supablur(convolution->convolution_amount, convolution->filter_scale, convolution->filter_box_factor,
								target, scratch_target, temporary_target, NONE, true, false, 0.0f, 0.0f);
						}
					}

					global_rasterizer_state.convolution_targets[convolution_index] = output_target;
				}
			}
		}

		rasterizer_shader_submit_reset();
		csmemset(global_rasterizer_state.convolution_targets, NONE, sizeof(global_rasterizer_state.convolution_targets));
	}

	return target;
}
