/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/light_volume_definitions.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_light_volumes.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: check the tag blocks before starting the draw. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif

#include <math.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\rasterizer_light_volumes.cpp"

enum
{
	k_maximum_light_volume_sprites = 256
};

enum
{
	VSH_CONSTANTS__TEXTURE_XFORM_START_INDEX = -78,
	VSH_CONSTANTS__TEXTURE_XFORM_COUNT = 8
};

/* ---------- prototypes */

static void rasterizer_light_volume_setup(void);
static void rasterizer_light_volume_aspect_compute_scale(s_light_volume const *volume, s_light_volume_render_func_data const *data, bool first_sprite, real input, real facing_dot, real *perpendicular_amount, real *cos_theta, real *sin_theta, real_vector2d *scale);
static void rasterizer_light_volume_compute_perspective_midpoint(s_light_volume_sprite const *sprites, bool perspective_correct, s_light_volume_sprite *result);

/* ---------- globals */

static real const k_light_volume_minimum_radius_ratio = 1.0f / 256.0f;
static real const k_degrees_per_radian = 57.29578f;

static bool light_volume_widget_ended = true;

/* ---------- public code */

void rasterizer_light_volume_start(void)
{
	light_volume_widget_ended = true;
	rasterizer_shader_submit_initialize();
}

void rasterizer_light_volume_stop(void)
{
	if (!light_volume_widget_ended)
	{
		rasterizer_widget_end();
	}
	light_volume_widget_ended = true;
}

#ifdef OPENH2_NATIVE
/* port: check all volumes before changing widget state. */
static void rasterizer_light_volume_check_definition(light_volume_definition const *definition)
{
	if (!cache_file_tag_block_valid<s_light_volume>(definition->volumes))
		throw std::runtime_error("Invalid light volumes");

	for (long index = 0; index < definition->volumes.count; index++)
	{
		s_light_volume const *volume = TAG_BLOCK_GET_ELEMENT(&definition->volumes, index, s_light_volume const);
		if (volume->sprite_count < 0 || volume->sprite_count > k_maximum_light_volume_sprites ||
			!cache_file_tag_block_valid<s_light_volume_aspect>(volume->aspect) ||
			!cache_file_tag_block_valid<s_light_volume_runtime_offset>(volume->runtime_offsets))
			throw std::runtime_error("Invalid light volume");
	}
}
#endif

void rasterizer_light_volume_draw(byte *render_data)
{
	s_light_volume_render_func_data const *data = (s_light_volume_render_func_data const *)render_data;

	if (data->definition_index != NONE)
	{
		light_volume_definition const *definition = (light_volume_definition const *)tag_get(LIGHT_VOLUME_DEFINITION_TAG, data->definition_index);
#ifdef OPENH2_NATIVE
		/* port: validate the authored sprites before drawing. */
		rasterizer_light_volume_check_definition(definition);
#endif
		if (definition->volumes.count > 0)
		{
			real_vector3d eye_vector;
			real distance = 0.0f;
			real fade_scale = 1.0f;
			long block_index;

			vector_from_points3d(&data->position, &render.camera.position, &eye_vector);
			distance = normalize3d(&eye_vector);
			if (definition->cutoff_distance_from_camera > definition->falloff_distance_from_camera)
			{
				fade_scale = PIN((definition->cutoff_distance_from_camera - distance) / (definition->cutoff_distance_from_camera - definition->falloff_distance_from_camera), 0.0f, 1.0f);
			}
			fade_scale = fade_scale * data->brightness;

			if (fade_scale > 0.0f)
			{
				rasterizer_light_volume_start();
				for (block_index = 0; block_index < definition->volumes.count; block_index++)
				{
					s_light_volume const *volume = TAG_BLOCK_GET_ELEMENT(&definition->volumes, block_index, s_light_volume);
					if (volume->sprite_count > 0)
					{
						real cos_theta;
						s_light_volume_runtime_offset const *runtime_offsets;
						real one_minus_facing;
						real_vector2d scale;
						real radius_input_offset;
						real perpendicular_amount;
						s_light_volume_sprite sprites[k_maximum_light_volume_sprites];
						real input_increment;
						real one_over_range;
						long sprite_index;
						real camera_facing_dot;
						real facing_scale;
						real sin_theta;
						bool fuzzy;
						real running_radius;
						real radius_modifier;

						fuzzy = TEST_FLAG(volume->flags, _light_volume_fuzzy_bit);
						camera_facing_dot = dot_product3d(&eye_vector, &data->direction);
						one_minus_facing = PIN(1.0f - fabsf(camera_facing_dot), 0.0f, 1.0f);
						facing_scale = 1.0f - volume->facing_function.evaluate(one_minus_facing, 0.0f);
						perpendicular_amount = 0.0f;
						cos_theta = 1.0f;
						sin_theta = 0.0f;
						scale.i = 1.0f;
						scale.j = 1.0f;
						runtime_offsets = NULL;
						input_increment = 1.0f / (volume->sprite_count - 1);
						radius_modifier = 1.0f;
						running_radius = 1.0f;
						one_over_range = 1.0f;
						radius_input_offset = 0.0f;

						if (volume->runtime_offsets.count == volume->sprite_count)
						{
							runtime_offsets = TAG_BLOCK_GET_ELEMENT(&volume->runtime_offsets, 0, s_light_volume_runtime_offset);
						}

						if (TEST_FLAG(volume->runtime_flags, _light_volume_runtime_exponential_radius_bit))
						{
							real r0 = volume->radius_function.evaluate_and_map_to_output_range(0.0f, facing_scale);
							real r1 = volume->radius_function.evaluate_and_map_to_output_range(1.0f, facing_scale);

							if (r1 > r0)
							{
								r0 = MAX(r0, r1 * k_light_volume_minimum_radius_ratio);
							}
							else
							{
								r1 = MAX(r1, r0 * k_light_volume_minimum_radius_ratio);
							}

							if (!realcmp(r0, 0.0f))
							{
								radius_modifier = power(r1 / r0, input_increment);
							}
							running_radius = r0;
							if (!realcmp(r0, r1))
							{
								one_over_range = 1.0f / (r1 - r0);
							}
							radius_input_offset = -r0 * one_over_range;
						}

						for (sprite_index = 0; sprite_index < volume->sprite_count; sprite_index++)
						{
							real input = 0.0f;
							real offset;
							real sprite_brightness;
							real sprite_radius;
							real_argb_color color;
							real_point3d point;

							if (TEST_FLAG(volume->runtime_flags, _light_volume_runtime_linear_offsets_bit))
							{
								real fraction = sprite_index * input_increment;
								input = fraction;
							}
							else if (TEST_FLAG(volume->runtime_flags, _light_volume_runtime_exponential_radius_bit))
							{
								input = one_over_range * running_radius + radius_input_offset;
								running_radius = running_radius * radius_modifier;
							}
							else if (runtime_offsets)
							{
								input = (1.0f - facing_scale) * runtime_offsets[sprite_index].parallel + runtime_offsets[sprite_index].perpendicular * facing_scale;
							}
							else
							{
								input = 0.0f;
							}

							offset = volume->offset_function.evaluate_and_map_to_output_range(input, facing_scale) * data->scale;
							sprite_radius = volume->radius_function.evaluate_and_map_to_output_range(input, facing_scale) * data->scale;
							sprite_brightness = volume->brightness_function.evaluate_and_map_to_output_range(input, facing_scale);

							rasterizer_light_volume_aspect_compute_scale(volume, data, sprite_index == 0, input, fabsf(camera_facing_dot), &perpendicular_amount, &cos_theta, &sin_theta, &scale);

							if (rasterizer_debug_options.light_volume_debug)
							{
								color = *global_real_argb_white;
							}
							else
							{
								volume->color_function.evaluate_color(volume->color_function.evaluate(input, facing_scale), &color.rgb);
								color.red = PIN(color.red * data->color.red, 0.0f, 1.0f);
								color.green = PIN(color.green * data->color.green, 0.0f, 1.0f);
								color.blue = PIN(color.blue * data->color.blue, 0.0f, 1.0f);
								color.alpha = PIN(sprite_brightness * fade_scale, 0.0f, 1.0f);
							}

							point_from_line3d(&data->position, &data->direction, offset, &point);

							match_assert(THIS_FILE, 241, sprite_index>=0 && sprite_index<NUMBEROF(sprites));
							sprites[sprite_index].position = point;
							sprites[sprite_index].scale.i = sprite_radius * scale.i;
							sprites[sprite_index].scale.j = sprite_radius * scale.j;
							sprites[sprite_index].color = real_argb_color_to_pixel32(&color);
						}

						rasterizer_light_volume_draw_sprites(sprites, volume->sprite_count, volume->bitmap.index, 0, cos_theta, sin_theta, false, false, fuzzy);
					}
				}
				rasterizer_light_volume_stop();
			}
		}
	}
}

bool rasterizer_light_volume_draw_sprites(s_light_volume_sprite const *sprites, long sprite_count, long bitmap_index, long sequence_index, real cos_theta, real sin_theta, bool perspective_midpoints, bool perspective_correct, bool fuzzy)
{
	bool failed = false;
	s_light_volume_sprite sprite_midpoints[k_maximum_light_volume_sprites];
	real_vector2d cos_sin_theta[k_maximum_light_volume_sprites];
	long sprite_index;

	if (fuzzy)
	{
		rasterizer_light_volume_stop();
	}
	else
	{
		rasterizer_light_volume_setup();
	}

	failed = rasterizer_widget_set_texture(fuzzy != false, rasterizer_debug_options.light_volume_debug ? NONE : bitmap_index, rasterizer_debug_options.light_volume_debug ? 1 : sequence_index, 0);
	if (!failed)
	{
		if (perspective_midpoints)
		{
			for (sprite_index = 0; sprite_index < sprite_count - 1; sprite_index++)
			{
				real_vector3d line_direction;
				real_vector3d view_direction;
				real_vector2d screen_vector;
				real segment_length;
				real cos_angle;
				real camera_distance;
				real theta;

				rasterizer_light_volume_compute_perspective_midpoint(&sprites[sprite_index], perspective_correct && rasterizer_debug_options.light_volume_perspective_midpoints, &sprite_midpoints[sprite_index]);
				vector_from_points3d(&render.camera.position, &sprite_midpoints[sprite_index].position, &view_direction);
				vector_from_points3d(&sprites[sprite_index].position, &sprites[sprite_index + 1].position, &line_direction);
				camera_distance = normalize3d(&view_direction);
				segment_length = normalize3d(&line_direction);
				cos_angle = dot_product3d(&view_direction, &line_direction);
				cos_angle = 0.0f;
				camera_distance = 0.0f;
				segment_length = 0.0f;

				if (render_camera_project_vector_to_screen(&line_direction, &sprite_midpoints[sprite_index].position, &render.projection.world_to_view, &render.projection.world_to_screen_size, true, true, &screen_vector))
				{
					match_assert(THIS_FILE, 355, screen_vector.i!=0.0f || screen_vector.j!=0.0f);
					theta = arctangent(screen_vector.j, screen_vector.i);
					cos_sin_theta[sprite_index].i = cosine(theta);
					cos_sin_theta[sprite_index].j = sine(theta);
				}
				else
				{
					cos_sin_theta[sprite_index].i = 1.0f;
					cos_sin_theta[sprite_index].j = 0.0f;
				}
			}
			sprites = sprite_midpoints;
			sprite_count--;
		}
		else
		{
			for (sprite_index = 0; sprite_index < sprite_count; sprite_index++)
			{
				cos_sin_theta[sprite_index].i = cos_theta;
				cos_sin_theta[sprite_index].j = sin_theta;
			}
		}

		for (sprite_index = 0; sprite_index < sprite_count; sprite_index++)
		{
			if (fuzzy)
			{
				real new_depth;
				real move_scale = 1.0f;
				real perspective_scale = 0.0f;
				real near_amount = 1.0f;
				real far_depth_scale = 1.0f;
				real_point3d point = sprites[sprite_index].position;
				real_vector3d to_camera;
				real z;
				real min_depth;
				real far_depth;

				vector_from_points3d(&sprites[sprite_index].position, &render.camera.position, &to_camera);
				z = -dot_product3d(&to_camera, &render.camera.forward);
				min_depth = PIN(z - sprites[sprite_index].scale.j * near_amount, render.camera.z_near, render.camera.z_far);
				far_depth = PIN(sprites[sprite_index].scale.j * far_depth_scale + z, render.camera.z_near, render.camera.z_far);

				if (far_depth > min_depth &&
					z != 0.0f &&
					rasterizer_fog_amazing_incredible_shit((void const *)NONE, min_depth, far_depth, _rasterizer_fog_mode_light_volumes, true, true, true, false, &new_depth) &&
					z != 0.0f &&
					z != new_depth)
				{
					real size_scale = ((new_depth / z) * perspective_scale) + (1.0f - perspective_scale);

					point_from_line3d(&sprites[sprite_index].position, &to_camera, -(z - new_depth) * sprites[sprite_index].scale.j * move_scale, &point);
					rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_light_volume_fuzzy);
					rasterizer_submit_stream_and_declaration_flush();
					rasterizer_synchronize_textures();

					real constants[VSH_CONSTANTS__TEXTURE_XFORM_COUNT][4] =
					{
						{ 1.0f, 0.0f, 0.0f, 0.0f },
						{ 0.0f, 1.0f, 0.0f, 0.0f },
						{ 1.0f, 0.0f, 0.0f, 0.0f },
						{ 0.0f, 1.0f, 0.0f, 0.0f },
						{ 1.0f, 0.0f, 0.0f, 0.0f },
						{ 0.0f, 1.0f, 0.0f, 0.0f },
						{ 1.0f, 0.0f, 0.0f, 0.0f },
						{ 0.0f, 1.0f, 0.0f, 0.0f }
					};
					D3DDevice::SetVertexShaderConstant(VSH_CONSTANTS__TEXTURE_XFORM_START_INDEX, constants, VSH_CONSTANTS__TEXTURE_XFORM_COUNT);
					rasterizer_widget_draw_sprite3d_rotated2(&point, new_depth, size_scale * MAX(sprites[sprite_index].scale.i, sprites[sprite_index].scale.j), size_scale * sprites[sprite_index].scale.j, cos_sin_theta[sprite_index].i, cos_sin_theta[sprite_index].j, sprites[sprite_index].color);
				}
			}
			else
			{
				rasterizer_widget_draw_sprite3d_rotated(&sprites[sprite_index].position, MAX(sprites[sprite_index].scale.i, sprites[sprite_index].scale.j), sprites[sprite_index].scale.j, cos_sin_theta[sprite_index].i, cos_sin_theta[sprite_index].j, sprites[sprite_index].color);
			}
		}
	}

	return !failed;
}

/* ---------- private code */

static void rasterizer_light_volume_setup(void)
{
	if (light_volume_widget_ended)
	{
		rasterizer_widget_begin(_rasterizer_widget_type_sprite, _rasterizer_widget_blend_mode_additive, FLAG(_rasterizer_widget_zbuffer_bit));
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		rasterizer_submit_pixel_shader(&pixel_shader);

		light_volume_widget_ended = false;
	}
}

static void rasterizer_light_volume_aspect_compute_scale(s_light_volume const *volume, s_light_volume_render_func_data const *data, bool first_sprite, real input, real facing_dot, real *perpendicular_amount, real *cos_theta, real *sin_theta, real_vector2d *scale)
{
	bool show_debug = false;
	real angle = 0.0f;

	match_assert(THIS_FILE, 534, volume);
	match_assert(THIS_FILE, 535, data);
	match_assert(THIS_FILE, 536, perpendicular_amount);
	match_assert(THIS_FILE, 537, cos_theta);
	match_assert(THIS_FILE, 538, sin_theta);
	match_assert(THIS_FILE, 539, scale);

	if (rasterizer_debug_options.light_volume_debug)
	{
		show_debug = true;
	}

	if (volume->aspect.count > 0 || show_debug)
	{
		s_light_volume_aspect const *aspect = volume->aspect.count > 0 ? TAG_BLOCK_GET_ELEMENT(&volume->aspect, 0, s_light_volume_aspect) : NULL;

		if (first_sprite)
		{
			real facing = PIN(2.0f * arccosine(facing_dot) / k_pi, 0.0f, 1.0f);
			real threshold = aspect ? PIN(2.0f * aspect->parallel_threshold_angle / k_pi, 0.0f, 0.9999f) : 0.0f;

			*perpendicular_amount = PIN((facing - threshold) / (1.0f - threshold), 0.0f, 1.0f);
			if (*perpendicular_amount > 0.0f)
			{
				if (aspect && aspect->parallel_exponent > 0.0f)
				{
					*perpendicular_amount = power(*perpendicular_amount, aspect->parallel_exponent);
				}
				else
				{
					*perpendicular_amount = 1.0f;
				}
			}

			{
				real_vector2d screen_direction;

				if ((*perpendicular_amount > 0.0f || show_debug) &&
					(render_camera_project_vector_to_screen(&data->direction, &data->position, &render.projection.world_to_view, &render.projection.world_to_screen_size, true, true, &screen_direction) || show_debug))
				{
					if (screen_direction.i != 0.0f || screen_direction.j != 0.0f)
					{
						angle = arctangent(screen_direction.j, screen_direction.i);
						*cos_theta = cosine(angle);
						*sin_theta = sine(angle);
					}

					if (rasterizer_debug_options.light_volume_debug)
					{
						char string[512];

						csnzprintf(string, sizeof(string), "%.1f deg (%d/%d pix)|naspect= %2.1%%f|nfacing= %2.1%%f|nthresh= %2.1%%f",
							angle * k_degrees_per_radian,
							(long)screen_direction.i,
							(long)screen_direction.j,
							100.0f * *perpendicular_amount,
							100.0f * facing,
							100.0f * threshold);
						render_debug_string_at_point(&data->position, string, global_real_argb_yellow);
					}
				}
			}
		}

		if (aspect)
		{
			if (*perpendicular_amount > 0.0f)
			{
				scale->i = aspect->parallel_scale - (aspect->parallel_scale - aspect->along_axis.evaluate_and_map_to_output_range(input, 0.0f)) * *perpendicular_amount;
				scale->j = aspect->parallel_scale - (aspect->parallel_scale - aspect->away_from_axis.evaluate_and_map_to_output_range(input, 0.0f)) * *perpendicular_amount;
			}
			else
			{
				scale->i = aspect->parallel_scale;
				scale->j = aspect->parallel_scale;
			}
		}
	}
}

static void rasterizer_light_volume_compute_perspective_midpoint(s_light_volume_sprite const *sprites, bool perspective_correct, s_light_volume_sprite *result)
{
	real_vector3d v1;
	real_vector3d camera_vector1;
	real weight;

	match_assert(THIS_FILE, 651, sprites);
	match_assert(THIS_FILE, 652, result);

	vector_from_points3d(&render.camera.position, &sprites[0].position, &v1);
	vector_from_points3d(&render.camera.position, &sprites[1].position, &camera_vector1);
	matrix4x3_transform_vector(&render.projection.world_to_view, &v1, &v1);
	matrix4x3_transform_vector(&render.projection.world_to_view, &camera_vector1, &camera_vector1);

	if (v1.k < 0.0f &&
		camera_vector1.k < 0.0f &&
		v1.k * v1.k * 4.0f > v1.i * v1.i &&
		v1.k * v1.k * 4.0f > v1.j * v1.j &&
		camera_vector1.k * camera_vector1.k * 4.0f > camera_vector1.i * camera_vector1.i &&
		camera_vector1.k * camera_vector1.k * 4.0f > camera_vector1.j * camera_vector1.j)
	{
		v1.k = -v1.k;
		camera_vector1.k = -camera_vector1.k;
		if (perspective_correct)
		{
			weight = 1.0f / (v1.k + camera_vector1.k);
		}
		else
		{
			v1.k = 1.0f;
			camera_vector1.k = 1.0f;
			weight = 0.5f;
		}

		result->position.x = (camera_vector1.k * sprites[0].position.x + v1.k * sprites[1].position.x) * weight;
		result->position.y = (camera_vector1.k * sprites[0].position.y + v1.k * sprites[1].position.y) * weight;
		result->position.z = (camera_vector1.k * sprites[0].position.z + v1.k * sprites[1].position.z) * weight;
		result->scale.i = (sprites[0].scale.i + sprites[1].scale.i) * 0.5f;
		result->scale.j = (sprites[0].scale.j + sprites[1].scale.j) * 0.5f;
		result->color = sprites[0].color;

		if (perspective_correct)
		{
			real di = (v1.k * camera_vector1.i - camera_vector1.k * v1.i) * 2.0f;
			real dj = (v1.k * camera_vector1.j - camera_vector1.k * v1.j) * 2.0f;
			real length_squared = di * di + dj * dj;

			if (length_squared >= 0.0f)
			{
				result->scale.i = square_root(length_squared) * weight * result->scale.i;
			}
		}
		else
		{
			real_vector3d direction;
			real segment_length;
			real cosine;
			real sine2;

			vector_from_points3d(&sprites[0].position, &sprites[1].position, &direction);
			segment_length = normalize3d(&direction);
			cosine = dot_product3d(&render.camera.forward, &direction);
			sine2 = PIN(1.0f - cosine * cosine, 0.0f, 1.0f);
			result->scale.i = square_root(sine2) * segment_length * result->scale.i;
		}
	}
	else
	{
		csmemset(result, 0, sizeof(*result));
	}
}
