/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\rasterizer_screen_effects.cpp"

#define SCREEN_EFFECT_DEFINITION_TAG 'egor'

enum
{
	k_screen_effect_input_count = 4,
	k_screen_effect_texture_stage_count = 4,
	k_screen_effect_minimum_convolution_size = 64
};

/* s_screen_effect_pass.target */
enum
{
	_screen_effect_target_framebuffer = 0,
	_screen_effect_target_texaccum,
	_screen_effect_target_texaccum_small,
	_screen_effect_target_texaccum_tiny
};

/* s_screen_effect_pass.texcoord_generation */
enum
{
	_screen_effect_texcoord_default = 0,
	_screen_effect_texcoord_viewport_normalized,
	_screen_effect_texcoord_viewport_relative,
	_screen_effect_texcoord_framebuffer_relative,
	_screen_effect_texcoord_zero
};

/* s_screen_effect_texcoord_offsets.flags */
enum
{
	_screen_effect_texcoord_scaled_by_z_far_bit = 0
};

/* s_screen_effect_convolution.flags */
enum
{
	_screen_effect_convolution_only_when_primary_active_bit = 0,
	_screen_effect_convolution_only_when_secondary_active_bit,
	_screen_effect_convolution_zoom_bit
};

/* ---------- types */

struct s_screen_effect_texcoord_offsets
{
	word flags[k_screen_effect_texture_stage_count];
	real_vector4d offsets[k_screen_effect_texture_stage_count];
};

struct s_screen_effect_convolution
{
	word flags;
	byte unknown2[0x42]; /* 0x02 */
	real convolution_amount;
	real filter_scale;
	real filter_box_factor;
	real zoom_falloff_radius;
	real zoom_cutoff_radius;
	real resolution_scale;
};

struct s_screen_effect_pass
{
	byte unknown0[0x8]; /* 0x00 */
	short shader_pass_index;
	byte unknownA[0x2]; /* 0x0A */
	char primary_off_secondary_off_implementation_index;
	char primary_on_secondary_off_implementation_index;
	char primary_off_secondary_on_implementation_index;
	char primary_on_secondary_on_implementation_index;
	byte unknown10[0x40]; /* 0x10 */
	word texcoord_generation[k_screen_effect_texture_stage_count];

	/* s_screen_effect_texcoord_offsets */
	tag_block texcoord_offsets;

	word target;
	byte unknown62[0x42]; /* 0x62 */

	/* s_screen_effect_convolution */
	tag_block convolutions;
};

struct s_screen_effect_definition
{
	byte unknown0[0x40]; /* 0x00 */
	tag_reference shader;
	byte unknown48[0x40]; /* 0x48 */

	/* s_screen_effect_pass */
	tag_block passes;
};

/* ---------- globals */

static real x_rasterizer_screen_effect_inputs[k_screen_effect_input_count];
static bool x_convolution_resolution_warning;

/* ---------- public code */

real rasterizer_screen_effect_get_input_value(long index)
{
	match_assert(THIS_FILE, 30, index>=0 && index<NUMBEROF(x_rasterizer_screen_effect_inputs));

	return x_rasterizer_screen_effect_inputs[index];
}

void rasterizer_screen_effect_draw(long shader_index, real const input_values[], long width, long height, s_rasterizer_screen_effect_vertex const *mesh_vertices)
{
	csmemcpy(x_rasterizer_screen_effect_inputs, input_values, sizeof(x_rasterizer_screen_effect_inputs));
	match_assert(THIS_FILE, 46, mesh_vertices);

	if (shader_index != NONE &&
		render.camera.viewport_bounds.x0 < render.camera.viewport_bounds.x1 &&
		render.camera.viewport_bounds.y0 < render.camera.viewport_bounds.y1 &&
		global_rasterizer_state.rasterizer_target == _rasterizer_target_render_primary)
	{
		long const render_layer = _render_layer_transparent;
		s_screen_effect_definition const *definition = (s_screen_effect_definition const *)tag_get(SCREEN_EFFECT_DEFINITION_TAG, shader_index);
		long viewport_size_x = render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0;
		long viewport_size_y = render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0;
		long texaccum_size_x = 0;
		long texaccum_size_y = 0;
		long scratch1_size_x = 0;
		long scratch1_size_y = 0;
		long scratch2_size_x = 0;
		long scratch2_size_y = 0;
		long scratch3_size_x = 0;
		long scratch3_size_y = 0;
		long shader_pass_count = shader_get_pass_count(definition->shader.index, 0, render_layer);
		real_rectangle2d viewport_bounds;
		long effect_pass_index;

		rasterizer_target_get_resolution(_rasterizer_target_texture_accumulate, &texaccum_size_x, &texaccum_size_y);
		rasterizer_target_get_resolution(_rasterizer_target_convolution0, &scratch1_size_x, &scratch1_size_y);
		rasterizer_target_get_resolution(_rasterizer_target_convolution1, &scratch2_size_x, &scratch2_size_y);
		rasterizer_target_get_resolution(_rasterizer_target_convolution2, &scratch3_size_x, &scratch3_size_y);

		viewport_bounds.x0 = (real)render.camera.viewport_bounds.x0;
		viewport_bounds.y0 = (real)render.camera.viewport_bounds.y0;
		viewport_bounds.x1 = (real)render.camera.viewport_bounds.x1;
		viewport_bounds.y1 = (real)render.camera.viewport_bounds.y1;

		for (effect_pass_index = 0; effect_pass_index < definition->passes.count; effect_pass_index++)
		{
			s_screen_effect_pass const *pass = TAG_BLOCK_GET_ELEMENT(&definition->passes, effect_pass_index, s_screen_effect_pass const);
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
				long target = NONE;
				bool rendered = false;

				switch (pass->target)
				{
				case _screen_effect_target_framebuffer:
					target = _rasterizer_target_render_primary;
					break;
				case _screen_effect_target_texaccum:
					target = _rasterizer_target_texture_accumulate;
					rasterizer_target_set_resolution(_rasterizer_target_texture_accumulate, viewport_size_x, viewport_size_y);
					break;
				case _screen_effect_target_texaccum_small:
					target = _rasterizer_target_texture_accumulate;
					rasterizer_target_set_resolution(_rasterizer_target_texture_accumulate, viewport_size_x / 2, viewport_size_y / 2);
					break;
				case _screen_effect_target_texaccum_tiny:
					target = _rasterizer_target_texture_accumulate;
					rasterizer_target_set_resolution(_rasterizer_target_texture_accumulate, viewport_size_x / 4, viewport_size_y / 4);
					break;
				default:
					match_unreachable(THIS_FILE, 162);
					break;
				}

				rendered = rasterizer_shader_submit_and_render_to_target(definition->shader.index, render_layer, shader_pass_index, implementation_index, target, false);
				if (rendered)
				{
					s_screen_effect_texcoord_offsets const *texcoord_offsets = NULL;
					long strip_index;
					long column_number;
					long row_offset;
					long texcoord_index;
					s_rasterizer_screen_effect_vertex const *source_vertex;

					if (pass->texcoord_offsets.count > 0)
					{
						texcoord_offsets = TAG_BLOCK_GET_ELEMENT(&pass->texcoord_offsets, 0, s_screen_effect_texcoord_offsets const);
					}

					for (strip_index = 0; strip_index < height - 1; strip_index++)
					{
						D3DDevice::Begin(D3DPT_TRIANGLESTRIP);
						for (column_number = 0; column_number < width; column_number++)
						{
							for (row_offset = 0; row_offset <= 1; row_offset++)
							{
								source_vertex = &mesh_vertices[(strip_index + row_offset) * width + column_number];
								for (texcoord_index = 0; texcoord_index < k_screen_effect_texture_stage_count; texcoord_index++)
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
										texcoord.i = (source_vertex->position.x - viewport_bounds.x0) / (viewport_bounds.x1 - viewport_bounds.x0);
										texcoord.j = (source_vertex->position.y - viewport_bounds.y0) / (viewport_bounds.y1 - viewport_bounds.y0);
										break;
									case _screen_effect_texcoord_viewport_relative:
										texcoord.i = source_vertex->position.x - viewport_bounds.x0;
										texcoord.j = source_vertex->position.y - viewport_bounds.y0;
										break;
									case _screen_effect_texcoord_framebuffer_relative:
										texcoord.i = source_vertex->position.x;
										texcoord.j = source_vertex->position.y;
										break;
									case _screen_effect_texcoord_zero:
										texcoord = *global_zero_vector4d;
										break;
									default:
										match_unreachable(THIS_FILE, 225);
										break;
									}

									if (texcoord_offsets != NULL)
									{
										add_vectors4d(&texcoord_offsets->offsets[texcoord_index], &texcoord, &texcoord);
										if (TEST_BIT(texcoord_offsets->flags[texcoord_index], _screen_effect_texcoord_scaled_by_z_far_bit))
										{
											texcoord.i *= render.camera.z_far;
											texcoord.j *= render.camera.z_far;
										}
									}

									D3DDevice::SetVertexData4f(texcoord_index + 1, texcoord.i, texcoord.j, texcoord.k, texcoord.l);
								}

								{
									real z = 16777215.0f;
									real w = 16777215.0f;
									real_point2d point;

									point.x = 0.0f;
									point.y = 0.0f;
									switch (pass->target)
									{
									case _screen_effect_target_framebuffer:
										point = source_vertex->position;
										break;
									case _screen_effect_target_texaccum:
										point.x = source_vertex->position.x - viewport_bounds.x0;
										point.y = source_vertex->position.y - viewport_bounds.y0;
										break;
									case _screen_effect_target_texaccum_small:
										point.x = (source_vertex->position.x - viewport_bounds.x0) / 2.0f;
										point.y = (source_vertex->position.y - viewport_bounds.y0) / 2.0f;
										break;
									case _screen_effect_target_texaccum_tiny:
										point.x = (source_vertex->position.x - viewport_bounds.x0) / 4.0f;
										point.y = (source_vertex->position.y - viewport_bounds.y0) / 4.0f;
										break;
									default:
										match_unreachable(THIS_FILE, 271);
										break;
									}

									D3DDevice::SetVertexData4f(D3DVSDE_POSITION, point.x, point.y, z, w);
								}
							}
						}
						D3DDevice::End();
					}

					for (long convolution_index = 0; convolution_index < pass->convolutions.count; convolution_index++)
					{
						s_screen_effect_convolution const *convolution = TAG_BLOCK_GET_ELEMENT(&pass->convolutions, convolution_index, s_screen_effect_convolution const);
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
							scratch_target = _rasterizer_target_convolution2;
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
							match_unreachable(THIS_FILE, 313);
						}

						if ((!TEST_BIT(convolution->flags, _screen_effect_convolution_only_when_primary_active_bit) || input_values[0] != 0.0f) &&
							(!TEST_BIT(convolution->flags, _screen_effect_convolution_only_when_secondary_active_bit) || input_values[1] != 0.0f))
						{
							long render_target_width = 0;
							long render_target_height = 0;
							long resized_width = 0;
							long resized_height = 0;

							rasterizer_target_get_resolution(target, &render_target_width, &render_target_height);
							resized_width = (long)MAX((real)render_target_width * convolution->resolution_scale, (real)k_screen_effect_minimum_convolution_size);
							resized_height = (long)MAX((real)render_target_height * convolution->resolution_scale, (real)k_screen_effect_minimum_convolution_size);

							long const maximum_pixels = 320 * 240;
							if (resized_width * resized_height > maximum_pixels)
							{
								real scale = square_root((real)maximum_pixels / (real)(render_target_width * render_target_height));

								resized_width = (long)((real)render_target_width * scale);
								resized_height = (long)((real)render_target_height * scale);
								if (resized_width < k_screen_effect_minimum_convolution_size || resized_height < k_screen_effect_minimum_convolution_size)
								{
									if (!x_convolution_resolution_warning)
									{
										error(_error_silent, "### WARNING screen effect \"%s\" pass #%d tried to set convolution#d to %dx%d pixels! (source was %dx%d)",
											tag_get_name(shader_index), effect_pass_index, resized_width, resized_height, render_target_width, render_target_height);
										x_convolution_resolution_warning = true;
									}
									resized_width = k_screen_effect_minimum_convolution_size;
									resized_height = k_screen_effect_minimum_convolution_size;
								}
							}

							rasterizer_target_set_resolution(scratch_target, resized_width, resized_height);
							rasterizer_target_set_resolution(temporary_target, resized_width, resized_height);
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
		}

		rasterizer_target_set_resolution(_rasterizer_target_texture_accumulate, texaccum_size_x, texaccum_size_y);
		rasterizer_target_set_resolution(_rasterizer_target_convolution0, scratch1_size_x, scratch1_size_y);

		/* an original bug: this is the resolution of _rasterizer_target_convolution1 */
		rasterizer_target_set_resolution(_rasterizer_target_convolution0, scratch2_size_x, scratch2_size_y);

		rasterizer_target_set_resolution(_rasterizer_target_convolution2, scratch3_size_x, scratch3_size_y);
		rasterizer_shader_submit_initialize();
		csmemset(global_rasterizer_state.convolution_targets, NONE, sizeof(global_rasterizer_state.convolution_targets));
	}
}
