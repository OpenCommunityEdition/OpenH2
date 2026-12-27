/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "effects/lens_flare_definitions.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/lights.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_lens_flares.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_lens_flares.cpp"

/* ---------- types */

struct lens_flare_occlusion_test_results
{
	short light_identifier;
	byte data[MAXIMUM_LENS_FLARES_PER_LIGHT][MAXIMUM_LENS_FLARE_WINDOWS];
};

/* ---------- prototypes */

static inline rasterizer_lens_flare_submit_parameters *lens_flare_parameters_get(short lens_flare_index);
static byte *lens_flare_occlusion_test_results_get(rasterizer_lens_flare_submit_parameters const *lens_flare_parameters);
static real lens_flare_evaluate_corona_rotation_function(short function, rasterizer_lens_flare_submit_parameters const *lens_flare_parameters);

/* ---------- globals */

static byte local_lens_flare_occlusion_test_results2[MAXIMUM_LENS_FLARE_MARKERS_PER_STRUCTURE+MAXIMUM_LENS_FLARES_PER_SKY][MAXIMUM_LENS_FLARE_WINDOWS];
static lens_flare_occlusion_test_results local_lens_flare_occlusion_test_results[MAXIMUM_LIGHTS_PER_MAP];
static rasterizer_lens_flare_submit_parameters local_lens_flare_parameters[MAXIMUM_LENS_FLARES_PER_FRAME];
static long local_lens_flare_count;

/* ---------- code */

static inline rasterizer_lens_flare_submit_parameters *lens_flare_parameters_get(short lens_flare_index)
{
	match_assert(THIS_FILE, 56, lens_flare_index>=0 && lens_flare_index<local_lens_flare_count);

	return &local_lens_flare_parameters[lens_flare_index];
}

static byte *lens_flare_occlusion_test_results_get(rasterizer_lens_flare_submit_parameters const *lens_flare_parameters)
{
	byte *result;

	match_assert(THIS_FILE, 69, lens_flare_parameters);

	if (lens_flare_parameters->light_index&FLAG(_lens_flare_parameters_light_index_structure_bit))
	{
		long window_index = lens_flare_parameters->compressed_window_index&_lens_flare_window_index_mask;
		long structure_lens_flare_index = ((lens_flare_parameters->light_index&_lens_flare_parameters_light_index_mask)<<16) | lens_flare_parameters->lens_flare_index;

		match_assert(THIS_FILE, 80, window_index>=0 && window_index<MAXIMUM_LENS_FLARE_WINDOWS);
		match_assert(THIS_FILE, 81, structure_lens_flare_index>=0 && structure_lens_flare_index<(MAXIMUM_LENS_FLARE_MARKERS_PER_STRUCTURE+MAXIMUM_LENS_FLARES_PER_SKY));

		result = &local_lens_flare_occlusion_test_results2[structure_lens_flare_index][window_index];
	}
	else
	{
		match_assert(THIS_FILE, 87, lens_flare_parameters->light_index>=0 && lens_flare_parameters->light_index<MAXIMUM_LIGHTS_PER_MAP);

		result = &local_lens_flare_occlusion_test_results[lens_flare_parameters->light_index].data[lens_flare_parameters->lens_flare_index][lens_flare_parameters->compressed_window_index&_lens_flare_window_index_mask];
	}

	return result;
}

static real lens_flare_evaluate_corona_rotation_function(short function, rasterizer_lens_flare_submit_parameters const *lens_flare_parameters)
{
	real_vector3d direction_vector;
	real_vector3d forward_vector;
	real_vector3d temp_vector;
	real dx = 1.0f;
	real dy = 0.0f;
	real result = 0.0f;

	match_assert(THIS_FILE, 111, lens_flare_parameters);

	uncompress_int32_to_real_vector3d(lens_flare_parameters->compressed_direction, &direction_vector);
	switch (function)
	{
	case _lens_flare_corona_rotation_function_none:
		break;
	case _lens_flare_corona_rotation_function_eye_in_light_space:
		cross_product3d(&direction_vector, &global_window_parameters.projection.view_to_world.forward, &temp_vector);
		cross_product3d(&temp_vector, &direction_vector, &temp_vector);
		forward_vector = global_window_parameters.camera.forward;
		dy = dot_product3d(&forward_vector, &temp_vector);
		dx = -dot_product3d(&forward_vector, &direction_vector);
		break;
	case _lens_flare_corona_rotation_function_light_in_eye_space:
		negate_vector3d(&direction_vector, &forward_vector);
		dy = dot_product3d(&forward_vector, &global_window_parameters.projection.view_to_world.forward);
		dx = -dot_product3d(&forward_vector, &global_window_parameters.projection.view_to_world.up);
		break;
	case _lens_flare_corona_rotation_function_eye_to_light_in_light_space:
		cross_product3d(&direction_vector, &global_window_parameters.projection.view_to_world.forward, &temp_vector);
		cross_product3d(&temp_vector, &direction_vector, &temp_vector);
		vector_from_points3d(&global_window_parameters.camera.position, &lens_flare_parameters->position, &forward_vector);
		dy = dot_product3d(&forward_vector, &temp_vector);
		dx = -dot_product3d(&forward_vector, &direction_vector);
		break;
	case _lens_flare_corona_rotation_function_eye_to_light_in_eye_space:
		vector_from_points3d(&global_window_parameters.camera.position, &lens_flare_parameters->position, &forward_vector);
		dy = dot_product3d(&forward_vector, &global_window_parameters.projection.view_to_world.forward);
		dx = -dot_product3d(&forward_vector, &global_window_parameters.projection.view_to_world.up);
		break;
	default:
		match_vassert(THIS_FILE, 144, false, "### ERROR unsupported lens flare corona rotation function");
	}

	if (function!=_lens_flare_corona_rotation_function_none && dy!=0.0f)
	{
		result = arctangent(dy, dx)/(2.0f*_pi);
	}

	return result;
}

void rasterizer_lens_flares_reset_for_new_map(void)
{
	csmemset(local_lens_flare_occlusion_test_results, 0, sizeof(local_lens_flare_occlusion_test_results));
	csmemset(local_lens_flare_occlusion_test_results2, 0, sizeof(local_lens_flare_occlusion_test_results2));
	local_lens_flare_count = 0;
}

void rasterizer_lens_flares_begin_for_new_frame(void)
{
	rasterizer_profile_begin(_rasterizer_profile_lens_flare_query);

	if (rasterizer_debug_options.lens_flares && !rasterizer_screenshot_in_progress())
	{
		short lens_flare_index;

		for (lens_flare_index = 0; lens_flare_index<local_lens_flare_count; lens_flare_index++)
		{
			rasterizer_lens_flare_submit_parameters *lens_flare_parameters = lens_flare_parameters_get(lens_flare_index);
			byte *occlusion = lens_flare_occlusion_test_results_get(lens_flare_parameters);
			byte new_occlusion;

			if (lens_flare_parameters->internal__occlusion_pixels>0)
			{
				long test_result = rasterizer_widget_get_occlusion_test_result(lens_flare_index);
				long occlusion_pixels = lens_flare_parameters->internal__occlusion_pixels;

				new_occlusion = (byte)MIN(UNSIGNED_CHAR_MAX, (UNSIGNED_CHAR_MAX*test_result + (occlusion_pixels>>1))/occlusion_pixels);
			}
			else
			{
				new_occlusion = 0;
			}

			if (!new_occlusion)
			{
				*occlusion = 0;
			}
			else if (new_occlusion>*occlusion)
			{
				*occlusion = (3*(*occlusion) + new_occlusion)/4;
			}
			else if (new_occlusion<*occlusion)
			{
				*occlusion = (*occlusion + new_occlusion)/2;
			}
		}

		local_lens_flare_count = 0;
	}

	rasterizer_profile_end(_rasterizer_profile_lens_flare_query);
}

void rasterizer_lens_flare_submit(rasterizer_lens_flare_submit_parameters const *parameters)
{
	static bool warned = false;

	match_assert(THIS_FILE, 224, parameters);
	match_assert(THIS_FILE, 225, parameters->definition);
	match_assert(THIS_FILE, 226, (parameters->compressed_window_index&_lens_flare_window_index_mask)==global_window_parameters.player_window_index);

	if (rasterizer_debug_options.lens_flares && !rasterizer_screenshot_in_progress() && global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
	{
		if (local_lens_flare_count<MAXIMUM_LENS_FLARES_PER_FRAME)
		{
			real_vector3d eye_to_corona_vector;
			real eye_to_corona_distance;

			vector_from_points3d(&global_window_parameters.camera.position, &parameters->position, &eye_to_corona_vector);
			eye_to_corona_distance = dot_product3d(&global_window_parameters.camera.forward, &eye_to_corona_vector);
			if ((parameters->definition->far_fade_distance==0.0f || eye_to_corona_distance<parameters->definition->far_fade_distance) &&
				(parameters->compressed_light_color>>24)>0)
			{
				long lens_flare_index = local_lens_flare_count++;
				rasterizer_lens_flare_submit_parameters *lens_flare_parameters = &local_lens_flare_parameters[lens_flare_index];

				csmemcpy(lens_flare_parameters, parameters, sizeof(*lens_flare_parameters));
				if (parameters->light_identifier==NONE)
				{
					if (parameters->light_index==NONE)
					{
						lens_flare_parameters->light_index = 0;
						SET_FLAG(lens_flare_parameters->light_index, _lens_flare_parameters_light_index_structure_bit, true);
						match_assert(THIS_FILE, 269, parameters->lens_flare_index>=0 && parameters->lens_flare_index<MAXIMUM_LENS_FLARES_PER_SKY);
					}
					else
					{
						long structure_lens_flare_index = (parameters->light_index<<16) | parameters->lens_flare_index;

						match_assert(THIS_FILE, 280, structure_lens_flare_index>=0 && structure_lens_flare_index<MAXIMUM_LENS_FLARE_MARKERS_PER_STRUCTURE);
						lens_flare_parameters->lens_flare_index = (short)((structure_lens_flare_index&UNSIGNED_SHORT_MAX)+MAXIMUM_LENS_FLARES_PER_SKY);
						lens_flare_parameters->light_index = (short)((structure_lens_flare_index>>16) | FLAG(_lens_flare_parameters_light_index_structure_bit));
					}
				}
				else
				{
					lens_flare_occlusion_test_results *occlusion_test_results = &local_lens_flare_occlusion_test_results[lens_flare_parameters->light_index];

					match_assert(THIS_FILE, 298, parameters->light_index>=0 && parameters->light_index<MAXIMUM_LIGHTS_PER_MAP);
					if (parameters->light_identifier!=occlusion_test_results->light_identifier)
					{
						csmemset(occlusion_test_results->data, 0, sizeof(occlusion_test_results->data));
						occlusion_test_results->light_identifier = lens_flare_parameters->light_identifier;
					}
				}
			}
		}
		else if (!warned)
		{
			error(_error_silent, "### ERROR too many lens flares submitted to frame");
			warned = true;
		}
	}
}

void rasterizer_lens_flares_submit_occlusion_tests(void)
{
	rasterizer_profile_begin(_rasterizer_profile_lens_flare_submit);
	rasterizer_profile_insert_section_begin("lensflare occlusion", NULL);

	if (rasterizer_debug_options.lens_flares && !rasterizer_screenshot_in_progress() && global_window_parameters.rasterizer_target==_rasterizer_target_render_primary && local_lens_flare_count>0)
	{
		short lens_flare_index;

		rasterizer_widget_begin(_rasterizer_widget_type_occlusion_test, 1);
		for (lens_flare_index = 0; lens_flare_index<local_lens_flare_count; lens_flare_index++)
		{
			rasterizer_lens_flare_submit_parameters *lens_flare_parameters = lens_flare_parameters_get(lens_flare_index);
			lens_flare_definition const *definition = lens_flare_parameters->definition;
			real_vector3d direction;

			uncompress_int32_to_real_vector3d(lens_flare_parameters->compressed_direction, &direction);
			if ((lens_flare_parameters->compressed_window_index&_lens_flare_window_index_mask)==global_window_parameters.player_window_index)
			{
				real_point3d point;
				real const k_sqrt2 = 1.4142135f;
				real radius = definition->occlusion_radius;

				switch (definition->occlusion_offset_direction)
				{
				case _lens_flare_occlusion_offset_direction_toward_viewer:
					{
						real offset = -definition->occlusion_radius;

						point_from_line3d(&lens_flare_parameters->position, &global_window_parameters.camera.forward, offset, &point);
					}
					break;
				case _lens_flare_occlusion_offset_direction_marker_forward:
					{
						real offset = k_sqrt2*definition->occlusion_radius;

						point_from_line3d(&lens_flare_parameters->position, &direction, offset, &point);
					}
					break;
				case _lens_flare_occlusion_offset_direction_none:
					point = lens_flare_parameters->position;
					break;
				default:
					match_vassert(THIS_FILE, 385, false, "### ERROR unsupported lens flare occlusion offset direction");
				}

				lens_flare_parameters->internal__occlusion_pixels = rasterizer_widget_submit_occlusion_test(&point, radius, lens_flare_index);
			}
		}
		rasterizer_widget_end();
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_lens_flare_submit);
}

void rasterizer_lens_flares_draw(void)
{
	rasterizer_profile_begin(_rasterizer_profile_lens_flare);
	rasterizer_profile_insert_section_begin("lensflares draw", NULL);

	if (rasterizer_debug_options.lens_flares && global_window_parameters.rasterizer_target==_rasterizer_target_render_primary && local_lens_flare_count>0)
	{
		short lens_flare_index;

		rasterizer_widget_begin(_rasterizer_widget_type_sprite, 0);
		for (lens_flare_index = 0; lens_flare_index<local_lens_flare_count; lens_flare_index++)
		{
			rasterizer_lens_flare_submit_parameters *lens_flare_parameters = lens_flare_parameters_get(lens_flare_index);
			byte *occlusion_test_result = lens_flare_occlusion_test_results_get(lens_flare_parameters);
			real_vector3d direction;

			uncompress_int32_to_real_vector3d(lens_flare_parameters->compressed_direction, &direction);
			if ((lens_flare_parameters->compressed_window_index&_lens_flare_window_index_mask)==global_window_parameters.player_window_index)
			{
				lens_flare_definition const *definition = lens_flare_parameters->definition;

				if (lens_flare_parameters->internal__occlusion_pixels>0 && (lens_flare_parameters->compressed_light_color>>24)>0 && definition->reflections.count>0)
				{
					real scale_functions[NUMBER_OF_LENS_FLARE_SCALE_FUNCTIONS];
					real_point3d corona_position;
					real corona_brightness = 1.0f;
					real_vector3d corona_axis;
					real corona_occlusion;
					real_vector3d eye_to_corona_vector;
					real corona_distance;
					real corona_rotation;
					real corona_screen_angle;

					corona_position = lens_flare_parameters->position;
					vector_from_points3d(&global_window_parameters.camera.position, &corona_position, &eye_to_corona_vector);
					corona_distance = dot_product3d(&global_window_parameters.camera.forward, &eye_to_corona_vector);
					scale_vector3d(&global_window_parameters.camera.forward, corona_distance, &corona_axis);
					subtract_vectors3d(&corona_axis, &eye_to_corona_vector, &corona_axis);
					scale_vector3d(&corona_axis, 2.0f, &corona_axis);
					corona_occlusion = *occlusion_test_result/255.0f;

					corona_brightness = definition->far_fade_distance>0.0f ? PIN((corona_distance-definition->far_fade_distance)/(definition->near_fade_distance-definition->far_fade_distance), 0.0f, 1.0f) : 1.0f;
					corona_brightness *= corona_occlusion;
					corona_brightness *= uncompress_int8_to_real((byte)(lens_flare_parameters->compressed_light_color>>24));
					corona_rotation = lens_flare_evaluate_corona_rotation_function(definition->corona_rotation_function, lens_flare_parameters)*definition->corona_rotation_function_scale;
					corona_screen_angle = arctangent(dot_product3d(&eye_to_corona_vector, &global_window_parameters.projection.view_to_world.forward), dot_product3d(&eye_to_corona_vector, &global_window_parameters.projection.view_to_world.left))*57.2957795f;

					{
						real denominator = definition->runtime_cosine_falloff_angle-definition->runtime_cosine_cutoff_angle;
						real scale = denominator==0.0f ? 1.0f : 1.0f/denominator;
						real bias = -scale*definition->runtime_cosine_cutoff_angle;

						normalize3d(&eye_to_corona_vector);
						scale_functions[_lens_flare_scale_function_none] = 1.0f;
						scale_functions[_lens_flare_scale_function_non_local_incident_angle] = PIN(-dot_product3d(&direction, &global_window_parameters.camera.forward)*scale + bias, 0.0f, 1.0f);
						scale_functions[_lens_flare_scale_function_local_incident_angle] = PIN(-dot_product3d(&direction, &eye_to_corona_vector)*scale + bias, 0.0f, 1.0f);
						scale_functions[_lens_flare_scale_function_viewer_angle] = PIN(dot_product3d(&global_window_parameters.camera.forward, &eye_to_corona_vector)*scale + bias, 0.0f, 1.0f);
					}

					if (corona_brightness>0.0f)
					{
						short reflection_index;
						real light_scale = uncompress_int8_to_real(lens_flare_parameters->compressed_light_scale);

						for (reflection_index = 0; reflection_index<definition->reflections.count; reflection_index++)
						{
							lens_flare_reflection const *reflection = TAG_BLOCK_GET_ELEMENT(&definition->reflections, reflection_index, lens_flare_reflection);
							real brightness_0 = reflection->brightness_lower_bounds;
							real brightness_1 = reflection->brightness_upper_bounds;
							real brightness = (brightness_1-brightness_0)*light_scale + brightness_0;

							brightness *= scale_functions[reflection->brightness_scale_function];
							brightness *= corona_brightness;

							if (reflection_index==0)
							{
								corona_brightness = brightness;
							}

							if (brightness>0.0f)
							{
								bool no_bitmap;
								pixel32 reflection_color;
								real_point3d point;
								real_vector2d scale;
								real rotation;
								real tint_factor;
								real radius_0 = reflection->radius_lower_bounds;
								real radius_1 = reflection->radius_upper_bounds;
								real radius = (radius_1-radius_0)*light_scale + radius_0;

								if (reflection->tint_color.alpha!=0.0f || reflection->tint_color.red!=0.0f || reflection->tint_color.green!=0.0f || reflection->tint_color.blue!=0.0f)
								{
									real_argb_color tint_color;

									tint_color.rgb = reflection->tint_color.rgb;
									tint_color.alpha = brightness;
									if (reflection->animation_function>_periodic_function_zero)
									{
										real_argb_color animation_color;
										real t;

										match_assert(THIS_FILE, 557, reflection->animation_period!=0.0f);
										t = periodic_function_evaluate(reflection->animation_function, (global_frame_parameters.time+reflection->animation_phase)/reflection->animation_period);
										rgb_colors_interpolate(
											&animation_color.rgb,
											reflection->animation_flags&(FLAG(_lens_flare_reflection_animation_color_interpolate_in_hsv_bit) | FLAG(_lens_flare_reflection_animation_color_interpolate_along_farthest_hue_path_bit)),
											&reflection->animation_color_lower_bound.rgb,
											&reflection->animation_color_upper_bound.rgb,
											t);
										scalars_interpolate(reflection->animation_color_lower_bound.alpha, reflection->animation_color_upper_bound.alpha, t, &animation_color.alpha);
										match_assert(THIS_FILE, 573, animation_color.alpha>=0.0f && animation_color.alpha<=1.0f);
										match_assert(THIS_FILE, 574, animation_color.red >=0.0f && animation_color.red <=1.0f);
										match_assert(THIS_FILE, 575, animation_color.green>=0.0f && animation_color.green<=1.0f);
										match_assert(THIS_FILE, 576, animation_color.blue >=0.0f && animation_color.blue <=1.0f);
										tint_color.alpha *= animation_color.alpha;
										tint_color.red *= animation_color.red;
										tint_color.green *= animation_color.green;
										tint_color.blue *= animation_color.blue;
									}
									reflection_color = real_argb_color_to_pixel32(&tint_color);
									tint_factor = reflection->tint_color.alpha;
								}
								else
								{
									reflection_color = (lens_flare_parameters->compressed_light_color&0x00ffffff) | (compress_real_to_int8_clamp(brightness)<<24);
									tint_factor = 1.0f;
								}

								if (reflection_index==0)
								{
									scale = definition->corona_radius_scale;
									rotation = corona_rotation+reflection->rotation_offset;
								}
								else
								{
									scale.i = scale.j = 1.0f;
									rotation = reflection->rotation_offset;
								}

								if (TEST_FLAG(reflection->flags, _lens_flare_reflection_rotate_from_center_of_screen_bit))
								{
									rotation += corona_screen_angle;
								}

								if (TEST_FLAG(reflection->flags, _lens_flare_reflection_radius_scaled_by_occlusion_bit))
								{
									radius *= corona_occlusion*0.5f + 0.5f;
								}

								if (TEST_FLAG(reflection->flags, _lens_flare_reflection_radius_not_scaled_by_distance_bit))
								{
									radius *= corona_distance;
								}

								point_from_line3d(&corona_position, &corona_axis, (reflection->offset), &point);
								no_bitmap = rasterizer_widget_set_texture(0, definition->primary_map.index, reflection->bitmap_index);
								if (no_bitmap)
								{
									break;
								}

								rasterizer_widget_set_tint_factor(tint_factor);
								if (TEST_FLAG(reflection->flags, _lens_flare_reflection_zbuffer_bit) && TEST_FLAG(lens_flare_parameters->compressed_window_index, _lens_flare_window_index_first_person_bit))
								{
									rasterizer_set_stencil_mode(_rasterizer_stencil_mode_reject);
								}
								else
								{
									rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
								}
								rasterizer_widget_draw_sprite3d(&point, radius, &scale, (_pi/180.0f)*rotation, reflection_color);
							}
						}
					}
				}
			}
			else
			{
				/* inferred: blam.exe has the registers of an else that compiles to nothing; what it contained is unknown */
			}
		}
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
		rasterizer_widget_end();

		if (rasterizer_debug_options.ray_of_buddha)
		{
			short lens_flare_index;

			for (lens_flare_index = 0; lens_flare_index<local_lens_flare_count; lens_flare_index++)
			{
				rasterizer_lens_flare_submit_parameters *lens_flare_parameters = lens_flare_parameters_get(lens_flare_index);

				if (lens_flare_parameters->internal__occlusion_pixels>0 &&
					(lens_flare_parameters->compressed_window_index&_lens_flare_window_index_mask)==global_window_parameters.player_window_index &&
					(lens_flare_parameters->definition->occlusion_radius==50.0f || TEST_FLAG(lens_flare_parameters->definition->flags, _lens_flare_sun_bit)))
				{
					rasterizer_sun_glow_draw(lens_flare_parameters);
				}
			}
		}
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_lens_flare);
}
