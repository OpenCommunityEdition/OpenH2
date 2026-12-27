/*
HUD_DRAW.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/texture_cache.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/hud_weapon.h"
#include "interface/interface.h"
#include "interface/weapon_hud_interface_definition.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\hud_draw.cpp"

/* ---------- macros */

#define NON_POWER_OF_TWO(x, y) ((((x) & ((x) - 1)) == 0 && (x) != 0 && ((y) & ((y) - 1)) == 0 && (y) != 0) ? FALSE : TRUE)

/* ---------- prototypes */

static real_rectangle2d const *get_sprite_clip_rect(long bitmap_index, short sequence_index, short frame);
static void hud_draw_bitmap_with_meter(long local_player_index, rasterizer_meter_parameters *meter_parameters, bitmap_data const *bitmap, hud_absolute_placement_definition const *absolute_placement, hud_placement_definition const *placement, real_rectangle2d const *clip, real scale, real theta, unsigned long color32, bool in_multiplayer, bool is_interface_bitmap, bool is_crosshair_bitmap);
static void hud_calculate_bitmap_bounds(bitmap_data const *bitmap, short placement_type, real_rectangle2d const *clip, real_rectangle2d *bounds, bool is_interface_bitmap);
static void hud_draw_bitmap_internal(rasterizer_meter_parameters *meter_parameters, bitmap_data const *bitmap, point2d const *point, real_rectangle2d const *clip, real_rectangle2d const *bounds, real_vector2d const *xy_scale, real theta, unsigned long color);
static void hud_draw_multitexture_overlay(long local_player_index, multitexture_overlay_hud_element_definition const *overlay, point2d const *point, real_rectangle2d const *clip, real_rectangle2d const *bounds, real_vector2d const *xy_scale, real theta, unsigned long color);

/* ---------- public code */

real hud_globals_get_scale(bool in_multiplayer)
{
	return 1.0f;
}

void hud_calculate_point(long local_player_index, hud_absolute_placement_definition const *absolute_placement, hud_placement_definition const *placement, bitmap_data const *bitmap_data, bool in_multiplayer, real override_scale, point2d *result)
{
	real scale = in_multiplayer && override_scale != 0.0f ?
		override_scale :
		hud_globals_get_scale(in_multiplayer && !TEST_FLAG(placement->multiplayer_scaling_flags, _hud_dont_scale_offset_bit));
	real_point2d temp_result;

	match_assert(THIS_FILE, 106, absolute_placement);
	match_assert(THIS_FILE, 107, placement);

	if (absolute_placement->corner < _hud_center)
	{
		temp_result.x = (TEST_FLAG(absolute_placement->corner, 0) ? -1 : 1) * placement->offset.x * scale +
			render.camera.window_bounds.n[TEST_FLAG(absolute_placement->corner, 0) ? 3 : 1] - render.camera.viewport_bounds.x0;
		temp_result.y = (TEST_FLAG(absolute_placement->corner, 1) ? -1 : 1) * placement->offset.y * scale +
			render.camera.window_bounds.n[TEST_FLAG(absolute_placement->corner, 1) ? 2 : 0] - render.camera.viewport_bounds.y0;
	}
	else
	{
		point2d origin;

		origin.x = (render.camera.window_bounds.x1 + render.camera.window_bounds.x0) / 2;
		origin.y = (render.camera.window_bounds.y1 + render.camera.window_bounds.y0) / 2;
		temp_result.x = placement->offset.x * scale + (origin.x - render.camera.viewport_bounds.x0);
		temp_result.y = placement->offset.y * scale + (origin.y - render.camera.viewport_bounds.y0);
	}

	if (bitmap_data)
	{
		switch (absolute_placement->corner)
		{
		case _hud_top_left:
			temp_result.x += bitmap_data->registration_point.x * scale;
			temp_result.y += bitmap_data->registration_point.y * scale;
			break;
		case _hud_top_right:
			temp_result.x += (bitmap_data->registration_point.x - bitmap_data->width) * scale;
			temp_result.y += bitmap_data->registration_point.y * scale;
			break;
		case _hud_bottom_left:
			temp_result.x += bitmap_data->registration_point.x * scale;
			temp_result.y += (bitmap_data->registration_point.y - bitmap_data->height) * scale;
			break;
		case _hud_bottom_right:
			temp_result.x += (bitmap_data->registration_point.x - bitmap_data->width) * scale;
			temp_result.y += (bitmap_data->registration_point.y - bitmap_data->height) * scale;
			break;
		case _hud_center:
			temp_result.x += (bitmap_data->width / 2 + bitmap_data->registration_point.x) * scale;
			temp_result.y += (bitmap_data->width / 2 + bitmap_data->registration_point.y) * scale;
			break;
		default:
			match_unreachable(THIS_FILE, 154);
			break;
		}
	}

	result->x = (short)real_to_long_round(temp_result.x);
	result->y = (short)real_to_long_round(temp_result.y);
}

void hud_retrieve_bitmap_and_bounding_rect(long bitmap_group_index, short sequence_index, short frame_index, bitmap_data **bitmap, real_rectangle2d const **clip)
{

	match_assert(THIS_FILE, 171, bitmap);
	match_assert(THIS_FILE, 172, clip);

	if (bitmap_group_index != NONE)
	{
		bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (sequence_index < group->sequences.count)
		{
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, bitmap_group_sequence);

			frame_index &= MASK(15);
			match_assert(THIS_FILE, 183, frame_index >= 0);

			if (sequence->sprites.count)
			{
				bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index % sequence->sprites.count, bitmap_group_sprite);

				*bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, sprite->bitmap_index, bitmap_data);
			}
			else
			{
				*bitmap = bitmap_group_get_bitmap_from_sequence(bitmap_group_index, sequence_index, frame_index);
			}
		}
	}

	if (*bitmap)
	{
		*clip = get_sprite_clip_rect(bitmap_group_index, sequence_index, frame_index);
	}
	else
	{
		*clip = NULL;
	}
}

static real_rectangle2d const *get_sprite_clip_rect(long bitmap_index, short sequence_index, short frame)
{
	real_rectangle2d const *result = NULL;

	if (bitmap_index != NONE && sequence_index != NONE && frame != NONE)
	{
		bitmap_group *group = bitmap_group_get(bitmap_index);

		if (sequence_index < group->sequences.count)
		{
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, bitmap_group_sequence);

			if (sequence->sprites.count)
			{
				bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame % sequence->sprites.count, bitmap_group_sprite);

				result = &sprite->bounds;
			}
		}
	}

	return result;
}

long get_flash_duration(hud_color_definition const *hud_color)
{
	return real_to_long_round(hud_color->flash_period * TICKS_PER_SECOND);
}

unsigned long get_flash_color(hud_color_definition const *hud_color_def, long reference_value)
{
	real_argb_color out_color;
	real_argb_color hud_color;
	real_argb_color hud_flash_color;
	real i_mod_stuff;
	real elapsed = 0.0f == hud_color_def->flash_period ? 0.0f : fmod((game_time_get() - reference_value) / (real)TICKS_PER_SECOND, hud_color_def->flash_period);

	pixel32_to_real_argb_color(hud_color_def->color, &hud_color);
	pixel32_to_real_argb_color(hud_color_def->flash_color, &hud_flash_color);

	if (elapsed != 0.0f && elapsed < hud_color_def->number_of_flashes * (hud_color_def->flash_delay + hud_color_def->flash_length))
	{
		real interval = hud_color_def->flash_delay + hud_color_def->flash_length;
		i_mod_stuff = 0.0f == interval ? 0.0f : fmod(elapsed, interval);

		if (!reference_value)
		{
			if (TEST_FLAG(hud_color_def->flash_flags, _hud_flash_reverse_colors_bit))
			{
				out_color = hud_color;
			}
			else
			{
				out_color = hud_flash_color;
			}
		}
		else
		{
			if (i_mod_stuff < hud_color_def->flash_length)
			{
				real t = 1.0f - (cos(i_mod_stuff / hud_color_def->flash_length * 6.283f) + 1.0f) / 2.0f;

				if (t < 0.0f)
				{
					t = 0.0f;
				}

				if (t > 1.0f)
				{
					t = 1.0f;
				}

				t = sqrt(t);

				if (TEST_FLAG(hud_color_def->flash_flags, _hud_flash_reverse_colors_bit))
				{
					vectors_interpolate(
						(real_vector3d const *)&hud_flash_color,
						(real_vector3d const *)&hud_color,
						t,
						(real_vector3d *)&out_color);
					scalars_interpolate(hud_flash_color.blue, hud_color.blue, t, &out_color.blue);
				}
				else
				{
					vectors_interpolate(
						(real_vector3d const *)&hud_color,
						(real_vector3d const *)&hud_flash_color,
						t,
						(real_vector3d *)&out_color);
					scalars_interpolate(hud_color.blue, hud_flash_color.blue, t, &out_color.blue);
				}
			}
			else if (TEST_FLAG(hud_color_def->flash_flags, _hud_flash_reverse_colors_bit))
			{
				out_color = hud_flash_color;
			}
			else
			{
				out_color = hud_color;
			}
		}
	}
	else
	{
		out_color = hud_color;
	}

	return real_argb_color_to_pixel32(&out_color);
}

void hud_draw_meter(long local_player_index, hud_absolute_placement_definition const *placement, meter_hud_element_definition const *meter, byte min_value, byte max_value, short draw_flags, real reference_time, real reference_value)
{
	bitmap_group *bitmap_group;
	bitmap_data *bitmap;

	bitmap_group = bitmap_group_get(meter->meter_bitmap.index);
	bitmap = bitmap_group_get_bitmap_from_sequence(meter->meter_bitmap.index, meter->sequence_index, 0);

	if (texture_cache_bitmap_precache(bitmap, 0.0f))
	{
		rasterizer_meter_parameters meter_parameters;
		real_rectangle2d const *clip = get_sprite_clip_rect(meter->meter_bitmap.index, meter->sequence_index, 0);
		real scale = hud_globals_get_scale(TEST_FLAG(draw_flags, _hud_draw_in_multiplayer_bit) && !TEST_FLAG(meter->placement.multiplayer_scaling_flags, _hud_dont_scale_offset_bit));
		bool is_interface_bitmap = bitmap_group->type == _bitmap_group_type_interface_bitmaps;
		unsigned long color32 = 0xFFFFFFFF;
		short minimum = MAX(meter->minimum_value, PIN(real_to_long_chop((real)(min_value * meter->alpha_multiplier + meter->alpha_bias)), 0, UNSIGNED_CHAR_MAX));
		short maximum = MAX(meter->minimum_value, PIN(real_to_long_chop((real)(max_value * meter->alpha_multiplier + meter->alpha_bias)), 0, UNSIGNED_CHAR_MAX));

		if (TEST_FLAG(draw_flags, _hud_draw_disabled_bit))
		{
			meter_parameters.gradient_min_color = 0;
			meter_parameters.gradient_max_color = 0;
			meter_parameters.background_color = meter->disabled_color & 0xFFFFFF;
			meter_parameters.flash_color = 0;
		}
		else if (!TEST_FLAG(meter->meter_flags, _hud_meter_switch_color_on_state_change))
		{
			real flash_fade = reference_time < 0.0f ? 0.0f : PIN(1.0f - reference_time, 0.0f, 1.0f);
			real_rgb_color flash_color;

			pixel32_to_real_rgb_color(meter->flash_color, &flash_color);
			flash_color.red *= flash_fade;
			flash_color.green *= flash_fade;
			flash_color.blue *= flash_fade;
			meter_parameters.gradient_min_color = (meter->min_color & 0xFFFFFF) | (minimum << 24);
			meter_parameters.gradient_max_color = meter->max_color & 0xFFFFFF;
			meter_parameters.flash_color = (real_rgb_color_to_pixel32(&flash_color) & 0xFFFFFF) | (maximum << 24);
		}
		else if (TEST_FLAG(draw_flags, _hud_draw_flashing_bit))
		{
			if (TEST_FLAG(meter->meter_flags, _hud_meter_interpolates_between_min_max_bit))
			{
				real_rgb_color min_color;
				real_rgb_color max_color;
				real_rgb_color color;

				pixel32_to_real_rgb_color(meter->min_color, &min_color);
				pixel32_to_real_rgb_color(meter->max_color, &max_color);

				rgb_colors_interpolate(
					&color,
					(meter->meter_flags << _hud_meter_interpolate_in_hsv_space_bit) & MASK(NUMBER_OF_RGB_COLORS_INTERPOLATE_FLAGS),
					&min_color,
					&max_color,
					TEST_FLAG(meter->meter_flags, _hud_meter_invert_interpolation_value_bit) ? 1.0f - reference_value : reference_value);
				meter_parameters.gradient_min_color = real_rgb_color_to_pixel32(&color) | (minimum << 24);
				meter_parameters.gradient_max_color = real_rgb_color_to_pixel32(&color);
				meter_parameters.flash_color = minimum << 24;
			}
			else
			{
				meter_parameters.gradient_min_color = (meter->max_color & 0xFFFFFF) | (minimum << 24);
				meter_parameters.gradient_max_color = meter->max_color & 0xFFFFFF;
				meter_parameters.flash_color = minimum << 24;
			}
		}
		else
		{
			meter_parameters.gradient_min_color = (meter->min_color & 0xFFFFFF) | (minimum << 24);
			meter_parameters.gradient_max_color = meter->min_color & 0xFFFFFF;
			meter_parameters.flash_color = minimum << 24;
		}

		meter_parameters.background_color = ((UNSIGNED_CHAR_MAX - (meter->empty_color >> 24)) << 24) | (meter->empty_color & 0xFFFFFF);
		meter_parameters.tint_color = real_alpha_intensity_to_pixel32(meter->fade, 1.0f - meter->opacity);
		meter_parameters.gradient = 1.0f;
		meter_parameters.flash_color_is_negative = false;
		meter_parameters.tint_mode_2 = true;
		hud_draw_bitmap_with_meter(
			local_player_index,
			&meter_parameters,
			bitmap,
			placement,
			&meter->placement,
			clip,
			scale,
			0.0f,
			color32,
			TEST_FLAG(draw_flags, _hud_draw_in_multiplayer_bit),
			is_interface_bitmap,
			false);
	}
}

void hud_draw_numbers(long local_player_index, hud_absolute_placement_definition const *placement, number_hud_element_definition const *numbers, short value, short decimal_value, short draw_flags, long flash_reference_time, real override_scale)
{
	long hud_number_index;

	hud_number_index = interface_get_tag_index(_interface_hud_digits);

	if (hud_number_index != NONE)
	{
		hud_number_definition *hud_number = hud_number_definition_get(hud_number_index);
		bitmap_group *bitmap_group = bitmap_group_get(hud_number->number_bitmap.index);
		bitmap_data *source_bitmap = bitmap_group_get_bitmap_from_sequence(hud_number->number_bitmap.index, 0, 0);
		bool use_kilometers = value > 999;

		if (texture_cache_bitmap_precache(source_bitmap, 0.0f))
		{
			bool is_negative = value < 0;
			real total_digits = (real)(numbers->digits + (numbers->fractional_digits && decimal_value != NONE ? MIN(numbers->fractional_digits, MAXIMUM_NUMBER_OF_HUD_DECIMAL_DIGITS) + 1 : 0));
			real extra_width = (real)(numbers->fractional_digits ? hud_number->decimal_point_width : 0);
			real scale = override_scale > 0.0f ?
				override_scale :
				hud_globals_get_scale(TEST_FLAG(draw_flags, _hud_draw_in_multiplayer_bit) && !TEST_FLAG(numbers->placement.multiplayer_scaling_flags, _hud_dont_scale_offset_bit));

			if (TEST_FLAG(numbers->number_flags, _hud_number_show_trailing_m))
			{
				total_digits += 1.0f;

				if (use_kilometers)
				{
					decimal_value = value * 10;
					value /= 1000;
				}
			}
			point2d corner;
			short digit_index;

			value = abs(value);
			hud_calculate_point(
				local_player_index,
				placement,
				&numbers->placement,
				NULL,
				TEST_FLAG(draw_flags, _hud_draw_in_multiplayer_bit),
				0.0f,
				&corner);

			switch (placement->corner)
			{
			case _hud_top_left:
			case _hud_bottom_left:
				corner.x = (short)(((total_digits - 2.0f) * hud_number->screen_width + extra_width) * scale + corner.x);
				break;
			case _hud_top_right:
			case _hud_bottom_right:
				break;
			case _hud_center:
				corner.x = (short)(((total_digits - 1.0f) * hud_number->screen_width + extra_width) * scale * 0.5f + corner.x);
				break;
			default:
				match_unreachable(THIS_FILE, 469);
				break;
			}

			if (source_bitmap)
			{
				unsigned long color = TEST_FLAG(draw_flags, _hud_draw_disabled_bit) ?
					numbers->colors.disabled_color :
					TEST_FLAG(draw_flags, _hud_draw_flashing_bit) ? get_flash_color(&numbers->colors, flash_reference_time) : numbers->colors.color;

				if (TEST_FLAG(numbers->number_flags, _hud_number_show_trailing_m))
				{
					point2d point;
					bitmap_data *number_bitmap;
					real_rectangle2d const *clip;

					point.x = corner.x;
					point.y = corner.y;
					number_bitmap = NULL;
					clip = NULL;
					hud_retrieve_bitmap_and_bounding_rect(
						hud_number->number_bitmap.index,
						0,
						use_kilometers ? _hud_number_kilometers_index : _hud_number_meters_index,
						&number_bitmap,
						&clip);
					match_assert(THIS_FILE, 491, source_bitmap==number_bitmap);
					hud_draw_bitmap_direct(
						number_bitmap,
						placement->corner,
						&point,
						clip,
						scale,
						0.0f,
						color,
						bitmap_group->type == _bitmap_group_type_interface_bitmaps);
					corner.x -= hud_number->screen_width * scale;
				}

				if (numbers->fractional_digits && decimal_value >= 0)
				{
					short digits_left = MIN(numbers->fractional_digits, MAXIMUM_NUMBER_OF_HUD_DECIMAL_DIGITS);

					for (digit_index = digits_left; digit_index < MAXIMUM_NUMBER_OF_HUD_DECIMAL_DIGITS; digit_index++)
					{
						decimal_value /= 10;
					}

					for (digit_index = 0; digit_index < digits_left; digit_index++)
					{
						short digit = decimal_value % 10;
						point2d point;
						bitmap_data *number_bitmap;
						real_rectangle2d const *clip;

						point.x = corner.x;
						point.y = corner.y;
						number_bitmap = NULL;
						clip = NULL;
						hud_retrieve_bitmap_and_bounding_rect(
							hud_number->number_bitmap.index,
							0,
							digit,
							&number_bitmap,
							&clip);
						match_assert(THIS_FILE, 515, source_bitmap==number_bitmap);
						hud_draw_bitmap_direct(
							number_bitmap,
							placement->corner,
							&point,
							clip,
							scale,
							0.0f,
							color,
							bitmap_group->type == _bitmap_group_type_interface_bitmaps);
						corner.x -= hud_number->screen_width * scale;
						decimal_value /= 10;
					}

					corner.x += hud_number->screen_width * scale;
					corner.x -= hud_number->decimal_point_width * scale;
					{
						short digit = _hud_number_decimal_index;
						point2d point;
						bitmap_data *number_bitmap;
						real_rectangle2d const *clip;

						point.x = corner.x;
						point.y = corner.y;
						number_bitmap = NULL;
						clip = NULL;
						hud_retrieve_bitmap_and_bounding_rect(
							hud_number->number_bitmap.index,
							0,
							digit,
							&number_bitmap,
							&clip);
						match_assert(THIS_FILE, 532, source_bitmap==number_bitmap);
						hud_draw_bitmap_direct(
							number_bitmap,
							placement->corner,
							&point,
							clip,
							scale,
							0.0f,
							color,
							bitmap_group->type == _bitmap_group_type_interface_bitmaps);
						corner.x -= hud_number->screen_width * scale;
					}
				}

				for (digit_index = 0; digit_index < numbers->digits; digit_index++)
				{
					short digit = value % 10;

					if (value || TEST_FLAG(numbers->number_flags, _hud_number_show_all_leading_zeros_bit))
					{
						point2d point;
						bitmap_data *number_bitmap;
						real_rectangle2d const *clip;

						point.x = corner.x;
						point.y = corner.y;
						number_bitmap = NULL;
						clip = NULL;
						hud_retrieve_bitmap_and_bounding_rect(
							hud_number->number_bitmap.index,
							0,
							digit,
							&number_bitmap,
							&clip);
						match_assert(THIS_FILE, 551, source_bitmap==number_bitmap);
						hud_draw_bitmap_direct(
							number_bitmap,
							placement->corner,
							&point,
							clip,
							scale,
							0.0f,
							color,
							bitmap_group->type == _bitmap_group_type_interface_bitmaps);
					}
					else
					{
						break;
					}

					corner.x -= hud_number->screen_width * scale;
					value /= 10;
				}

				if (is_negative)
				{
					point2d point;
					bitmap_data *number_bitmap;
					real_rectangle2d const *clip;

					point.x = corner.x;
					point.y = corner.y;
					number_bitmap = NULL;
					clip = NULL;
					hud_retrieve_bitmap_and_bounding_rect(
						hud_number->number_bitmap.index,
						0,
						_hud_number_negative_sign_index,
						&number_bitmap,
						&clip);
					match_assert(THIS_FILE, 571, source_bitmap==number_bitmap);
					hud_draw_bitmap_direct(
						number_bitmap,
						placement->corner,
						&point,
						clip,
						scale,
						0.0f,
						color,
						bitmap_group->type == _bitmap_group_type_interface_bitmaps);
				}
			}
		}
	}
}

void hud_draw_static_element(long local_player_index, hud_absolute_placement_definition const *placement, static_hud_element_definition const *static_element, short draw_flags, long flash_reference_time)
{
	bitmap_group *bitmap_group;
	bitmap_data *source_bitmap;

	bitmap_group = bitmap_group_get(static_element->interface_bitmap.index);
	source_bitmap = bitmap_group_get_bitmap_from_sequence(static_element->interface_bitmap.index, static_element->sequence_index, 0);

	if (texture_cache_bitmap_precache(source_bitmap, 0.0f))
	{
		real_rectangle2d const *clip = get_sprite_clip_rect(static_element->interface_bitmap.index, static_element->sequence_index, 0);
		unsigned long color = TEST_FLAG(draw_flags, _hud_draw_disabled_bit) ?
			static_element->colors.disabled_color :
			TEST_FLAG(draw_flags, _hud_draw_flashing_bit) ? get_flash_color(&static_element->colors, flash_reference_time) : static_element->colors.color;

		real scale = hud_globals_get_scale(TEST_FLAG(draw_flags, _hud_draw_in_multiplayer_bit) && !TEST_FLAG(static_element->placement.multiplayer_scaling_flags, _hud_dont_scale_offset_bit));
		bool is_interface_bitmap = bitmap_group->type == _bitmap_group_type_interface_bitmaps;
		short overlay_index;

		hud_draw_bitmap(
			local_player_index,
			source_bitmap,
			placement,
			&static_element->placement,
			clip,
			scale,
			0.0f,
			color,
			TEST_FLAG(draw_flags, _hud_draw_in_multiplayer_bit),
			is_interface_bitmap,
			false);

		for (overlay_index = 0; overlay_index < static_element->multitexture_overlays.count; overlay_index++)
		{
			multitexture_overlay_hud_element_definition *overlay = TAG_BLOCK_GET_ELEMENT(&static_element->multitexture_overlays, overlay_index, multitexture_overlay_hud_element_definition);
			real_rectangle2d default_clip;
			real_vector2d xy_scale;
			real_rectangle2d local_box;
			point2d point;

			default_clip.x0 = 0.0f;
			default_clip.x1 = 1.0f;
			default_clip.y0 = 0.0f;
			default_clip.y1 = 1.0f;

			if (is_interface_bitmap)
			{
				default_clip.x1 *= source_bitmap->width;
				default_clip.y1 *= source_bitmap->height;
			}

			if (!clip)
			{
				clip = &default_clip;
			}

			scale_vector2d(&static_element->placement.scale, scale, &xy_scale);
			hud_calculate_point(
				local_player_index,
				placement,
				&static_element->placement,
				NULL,
				TEST_FLAG(draw_flags, _hud_draw_in_multiplayer_bit) && !TEST_FLAG(static_element->placement.multiplayer_scaling_flags, _hud_dont_scale_offset_bit),
				0.0f,
				&point);
			hud_calculate_bitmap_bounds(source_bitmap, placement->corner, clip, &local_box, is_interface_bitmap);
			hud_draw_multitexture_overlay(local_player_index, overlay, &point, clip, &local_box, &xy_scale, 0.0f, color);
		}
	}
}

void hud_draw_weapon_overlays(long local_player_index, hud_absolute_placement_definition const *placement, weapon_hud_overlay_definition const *overlays, long type_flags, long reference_time, short draw_flags, bool in_multiplayer)
{
	int index;

	for (index = 0; index < overlays->items.count; index++)
	{
		weapon_hud_overlay_item *item = TAG_BLOCK_GET_ELEMENT(&overlays->items, index, weapon_hud_overlay_item);

		if (!TEST_FLAG(item->flags, _hud_overlay_runtime_invalid_bit) && (type_flags & item->type))
		{
			real scale = hud_globals_get_scale(in_multiplayer && !TEST_FLAG(item->placement.multiplayer_scaling_flags, _hud_dont_scale_offset_bit));
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(overlays->bitmap.index)->sequences, item->sequence_index, bitmap_group_sequence);
			short frame_index;
			unsigned long color;

			if (TEST_FLAG(item->flags, _hud_overlay_flashes_bit) && TEST_FLAG(draw_flags, _hud_draw_flashing_bit))
			{
				color = get_flash_color(&item->colors, reference_time);
			}
			else
			{
				color = item->colors.color;
			}

			if (TEST_FLAG(item->flags, _hud_overlay_flashes_bit) && TEST_FLAG(draw_flags, _hud_draw_flashing_bit) && item->frame_rate > 0)
			{
				frame_index = (short)((game_time_get() - reference_time) / item->frame_rate / TICKS_PER_SECOND % sequence->sprites.count);
			}
			else
			{
				frame_index = 0;
			}

			{
				bitmap_data *source_bitmap = NULL;
				real_rectangle2d const *clip = NULL;

				hud_retrieve_bitmap_and_bounding_rect(
					overlays->bitmap.index,
					item->sequence_index,
					frame_index,
					&source_bitmap,
					&clip);

				if (source_bitmap && texture_cache_bitmap_precache(source_bitmap, 0.0f))
				{
					hud_draw_bitmap(
						local_player_index,
						source_bitmap,
						placement,
						&item->placement,
						clip,
						scale,
						0.0f,
						color,
						in_multiplayer,
						false,
						false);
				}
			}
		}
	}
}

void hud_draw_bitmap(long local_player_index, bitmap_data const *bitmap, hud_absolute_placement_definition const *absolute_placement, hud_placement_definition const *placement, real_rectangle2d const *clip, real scale, real theta, unsigned long color, bool in_multiplayer, bool is_interface_bitmap, bool is_crosshair_bitmap)
{
	hud_draw_bitmap_with_meter(
		local_player_index,
		NULL,
		bitmap,
		absolute_placement,
		placement,
		clip,
		scale,
		theta,
		color,
		in_multiplayer,
		is_interface_bitmap,
		is_crosshair_bitmap);
}

static void hud_draw_bitmap_with_meter(long local_player_index, rasterizer_meter_parameters *meter_parameters, bitmap_data const *bitmap, hud_absolute_placement_definition const *absolute_placement, hud_placement_definition const *placement, real_rectangle2d const *clip, real scale, real theta, unsigned long color32, bool in_multiplayer, bool is_interface_bitmap, bool is_crosshair_bitmap)
{
	real_rectangle2d default_clip;

	default_clip.x0 = 0.0f;
	default_clip.x1 = 1.0f;
	default_clip.y0 = 0.0f;
	default_clip.y1 = 1.0f;

	if (is_interface_bitmap)
	{
		default_clip.x1 *= bitmap->width;
		default_clip.y1 *= bitmap->height;
	}

	if (!clip)
	{
		clip = &default_clip;
	}

	{
		real_vector2d xy_scale;
		real_rectangle2d local_box;
		point2d point;

		scale_vector2d(&placement->scale, scale, &xy_scale);
		hud_calculate_point(
			local_player_index,
			absolute_placement,
			placement,
			NULL,
			in_multiplayer && !TEST_FLAG(placement->multiplayer_scaling_flags, _hud_dont_scale_offset_bit),
			0.0f,
			&point);
		hud_calculate_bitmap_bounds(bitmap, absolute_placement->corner, clip, &local_box, is_interface_bitmap);
		hud_draw_bitmap_internal(meter_parameters, bitmap, &point, clip, &local_box, &xy_scale, theta, color32);
	}
}

void hud_draw_bitmap_direct(bitmap_data const *bitmap, short placement, point2d const *point, real_rectangle2d const *clip, real scale, real theta, unsigned long color, bool is_interface_bitmap)
{
	real_rectangle2d default_clip;

	default_clip.x0 = 0.0f;
	default_clip.x1 = 1.0f;
	default_clip.y0 = 0.0f;
	default_clip.y1 = 1.0f;

	if (is_interface_bitmap)
	{
		default_clip.x1 *= bitmap->width;
		default_clip.y1 *= bitmap->height;
	}

	if (!clip)
	{
		clip = &default_clip;
	}

	{
		real_vector2d xy_scale;
		real_rectangle2d local_box;

		xy_scale.i = scale;
		xy_scale.j = scale;
		hud_calculate_bitmap_bounds(bitmap, placement, clip, &local_box, is_interface_bitmap);
		hud_draw_bitmap_internal(NULL, bitmap, point, clip, &local_box, &xy_scale, theta, color);
	}
}

/* ---------- private code */

static void hud_calculate_bitmap_bounds(bitmap_data const *bitmap, short placement_type, real_rectangle2d const *clip, real_rectangle2d *bounds, bool is_interface_bitmap)
{
	real width;
	real height;

	width = (clip->x1 - clip->x0) * (is_interface_bitmap ? 1 : bitmap->width);
	height = (clip->y1 - clip->y0) * (is_interface_bitmap ? 1 : bitmap->height);

	switch (placement_type)
	{
	case _hud_top_left:
		bounds->x0 = 0.0f;
		bounds->x1 = width;
		bounds->y0 = 0.0f;
		bounds->y1 = height;
		break;
	case _hud_top_right:
		bounds->x0 = -width;
		bounds->x1 = 0.0f;
		bounds->y0 = 0.0f;
		bounds->y1 = height;
		break;
	case _hud_bottom_left:
		bounds->x0 = 0.0f;
		bounds->x1 = width;
		bounds->y0 = -height;
		bounds->y1 = 0.0f;
		break;
	case _hud_bottom_right:
		bounds->x0 = -width;
		bounds->x1 = 0.0f;
		bounds->y0 = -height;
		bounds->y1 = 0.0f;
		break;
	case _hud_center:
		bounds->x0 = -width / 2.0f;
		bounds->x1 = width / 2.0f;
		bounds->y0 = -height / 2.0f;
		bounds->y1 = height / 2.0f;
		break;
	default:
		match_unreachable(THIS_FILE, 865);
		break;
	}
}

static void hud_draw_bitmap_internal(rasterizer_meter_parameters *meter_parameters, bitmap_data const *bitmap, point2d const *point, real_rectangle2d const *clip, real_rectangle2d const *bounds, real_vector2d const *xy_scale, real theta, unsigned long color)
{
	dynamic_screen_vertex vertices[4];
	rasterizer_dynamic_screen_geometry_parameters parameters;
	real sine_theta;
	real cosine_theta;
	short vertex_index;

	sine_theta = sine(theta);
	cosine_theta = cosine(theta);

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		real u = ((vertex_index + 1) & 2) ? clip->x1 : clip->x0;
		real v = vertex_index > 1 ? clip->y1 : clip->y0;
		real x = ((vertex_index + 1) & 2) ? bounds->x1 : bounds->x0;
		real y = vertex_index > 1 ? bounds->y1 : bounds->y0;

		vertices[vertex_index].position.x = (real)(point->x + real_to_long_round((x * cosine_theta - y * sine_theta) * xy_scale->i));
		vertices[vertex_index].position.y = (real)(point->y + real_to_long_round((x * sine_theta + y * cosine_theta) * xy_scale->j));
		vertices[vertex_index].texcoord.x = u;
		vertices[vertex_index].texcoord.y = v;
		vertices[vertex_index].color = color;
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.meter_parameters = meter_parameters;
	parameters.point_sampled = meter_parameters && render_globals.player_window_count <= 1;
	parameters.framebuffer_blend_function = _shader_framebuffer_blend_function_alpha_multiply_add;
	parameters.map[0] = (bitmap_data *)bitmap;
	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
}

static void hud_draw_multitexture_overlay(long local_player_index, multitexture_overlay_hud_element_definition const *overlay, point2d const *point, real_rectangle2d const *clip, real_rectangle2d const *bounds, real_vector2d const *xy_scale, real theta, unsigned long color)
{
	dynamic_screen_vertex vertices[4];
	rasterizer_dynamic_screen_geometry_parameters parameters;
	real_point2d texture_offset[3];
	real_rgb_color texture_tint[3];
	real texture_fade[3];
	real_vector2d geometry_offset;
	weapon_interface_state weapon_state;
	short vertex_index;
	short map_index;
	short effector_index;
	real sine_theta;
	real cosine_theta;

	sine_theta = sine(theta);
	cosine_theta = cosine(theta);
	texture_offset[0].x = overlay->map_offset[0].i;
	texture_offset[0].y = overlay->map_offset[0].j;
	texture_offset[1].x = overlay->map_offset[1].i;
	texture_offset[1].y = overlay->map_offset[1].j;
	texture_offset[2].x = overlay->map_offset[2].i;
	texture_offset[2].y = overlay->map_offset[2].j;
	texture_tint[0].red = 0.0f;
	texture_tint[0].green = 0.0f;
	texture_tint[0].blue = 0.0f;
	texture_tint[1].red = 0.0f;
	texture_tint[1].green = 0.0f;
	texture_tint[1].blue = 0.0f;
	texture_tint[2].red = 0.0f;
	texture_tint[2].green = 0.0f;
	texture_tint[2].blue = 0.0f;
	texture_fade[0] = 1.0f;
	texture_fade[1] = 1.0f;
	texture_fade[2] = 1.0f;
	geometry_offset.i = 0.0f;
	geometry_offset.j = 0.0f;

	hud_build_weapon_state(local_player_index, NULL, NULL, &weapon_state, NULL, NULL);

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		real u = ((vertex_index + 1) & 2) ? clip->x1 : clip->x0;
		real v = vertex_index > 1 ? clip->y1 : clip->y0;
		real x = ((vertex_index + 1) & 2) ? bounds->x1 : bounds->x0;
		real y = vertex_index > 1 ? bounds->y1 : bounds->y0;

		vertices[vertex_index].position.x = (real)(point->x + real_to_long_round((x * cosine_theta - y * sine_theta) * xy_scale->i));
		vertices[vertex_index].position.y = (real)(point->y + real_to_long_round((x * sine_theta + y * cosine_theta) * xy_scale->j));
		vertices[vertex_index].texcoord.x = u;
		vertices[vertex_index].texcoord.y = v;
		vertices[vertex_index].color = color;
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.meter_parameters = NULL;
	parameters.point_sampled = render_globals.player_window_count <= 1;
	parameters.map[0] = bitmap_group_get_bitmap_from_sequence(overlay->map[0].index, 0, 0);
	parameters.map[1] = bitmap_group_get_bitmap_from_sequence(overlay->map[1].index, 0, 0);
	parameters.map[2] = bitmap_group_get_bitmap_from_sequence(overlay->map[2].index, 0, 0);

	for (map_index = 0; map_index < k_maximum_dynamic_screen_geometry_maps; map_index++)
	{
		if (parameters.map[map_index])
		{
			real_vector2d texture_scale;

			texture_scale.i = overlay->map_scale[map_index].i == 0.0f ? 1.0f : 1.0f / overlay->map_scale[map_index].i;
			texture_scale.j = overlay->map_scale[map_index].j == 0.0f ? 1.0f : 1.0f / overlay->map_scale[map_index].j;

			if (NON_POWER_OF_TWO(parameters.map[map_index]->width, parameters.map[map_index]->height))
			{
				parameters.map_texture_scale[map_index].i = 1.0f / parameters.map[map_index]->width;
				parameters.map_texture_scale[map_index].j = 1.0f / parameters.map[map_index]->height;
			}
			else
			{
				parameters.map_texture_scale[map_index].i = 1.0f;
				parameters.map_texture_scale[map_index].j = 1.0f;
			}

			parameters.map_offset[map_index] = &texture_offset[map_index];
			parameters.map_scale[map_index].i = texture_scale.i;
			parameters.map_scale[map_index].j = texture_scale.j;
			parameters.map_wrapped[map_index] = overlay->map_clamp[map_index] > 0;
		}

		if (map_index < 2)
		{
			short *out_modes[2];

			out_modes[0] = &parameters.map0_to_1_blend_function;
			out_modes[1] = &parameters.map1_to_2_blend_function;

			switch (overlay->map_blending_function[map_index])
			{
			case _hud_multitexture_overlay_hud_element_blend_function_add:
				*out_modes[map_index] = 0;
				break;
			case _hud_multitexture_overlay_hud_element_blend_function_subtract:
				*out_modes[map_index] = 2;
				break;
			case _hud_multitexture_overlay_hud_element_blend_function_multiply:
				*out_modes[map_index] = 1;
				break;
			case _hud_multitexture_overlay_hud_element_blend_function_multiply2x:
				*out_modes[map_index] = 3;
				break;
			case _hud_multitexture_overlay_hud_element_blend_function_dot:
				*out_modes[map_index] = 4;
				break;
			}
		}
		else
		{
			parameters.framebuffer_blend_function = overlay->framebuffer_blend_function;
		}
	}

	for (effector_index = 0; effector_index < overlay->functions.count; effector_index++)
	{
		static real theta;
		multitexture_overlay_hud_element_effector_definition *effector;
		real source_value;
		real dest_value;
		real_rgb_color dest_color;

		theta += 0.05f;
		effector = TAG_BLOCK_GET_ELEMENT(&overlay->functions, effector_index, multitexture_overlay_hud_element_effector_definition);

		switch (effector->source)
		{
		case _hud_multitexture_overlay_effector_source_player_pitch:
		{
			real_vector3d direction;
			real_euler_angles2d angles;

			unit_get_aiming_vector(USER_GET_UNIT_INDEX(local_player_index), &direction);
			euler_angles2d_from_vector3d(&angles, &direction);
			source_value = angles.pitch;
			break;
		}
		case _hud_multitexture_overlay_effector_source_player_pitch_tangent:
			source_value = 0.0f;
			break;
		case _hud_multitexture_overlay_effector_source_player_yaw:
			source_value = 0.0f;
			break;
		case _hud_multitexture_overlay_effector_source_weapon_ammo_loaded:
			source_value = (real)weapon_state.magazines[0].rounds_loaded;
			break;
		case _hud_multitexture_overlay_effector_source_weapon_ammo_total:
			source_value = (real)weapon_state.magazines[0].rounds_inventory;
			break;
		case _hud_multitexture_overlay_effector_source_weapon_heat:
			source_value = weapon_state.heat;
			break;
		case _hud_multitexture_overlay_effector_source_explicit:
			source_value = effector->in_bounds[0];
			break;
		case _hud_multitexture_overlay_effector_source_zoom_level:
			source_value = (real)player_control_get_zoom_level(local_player_index);
			break;
		}

		if (effector->in_bounds[1] != effector->in_bounds[0] && effector->out_bounds[1] != effector->out_bounds[0])
		{
			real t = PIN((source_value - effector->in_bounds[0]) / (effector->in_bounds[1] - effector->in_bounds[0]), 0.0f, 1.0f);

			scalars_interpolate(effector->out_bounds[0], effector->out_bounds[1], t, &dest_value);
			rgb_colors_interpolate(
				&dest_color,
				0,
				&effector->tint_color_lower_bounds,
				&effector->tint_color_upper_bounds,
				t);
		}
		else
		{
			dest_value = effector->out_bounds[0];
			dest_color = effector->tint_color_lower_bounds;
		}

		switch (effector->destination)
		{
		case _hud_multitexture_overlay_effector_destination_geometry_offset:
			geometry_offset.i = effector->destination_type == _hud_multitexture_overlay_effector_type_horizontal_offset ? dest_value : 0.0f;
			geometry_offset.j = effector->destination_type == _hud_multitexture_overlay_effector_type_vertical_offset ? dest_value : 0.0f;
			parameters.offset = &geometry_offset;
			break;
		case _hud_multitexture_overlay_effector_destination_primary_map:
			if (effector->destination_type == _hud_multitexture_overlay_effector_type_tint)
			{
				texture_tint[0] = dest_color;
				parameters.map_tint[0][0] = &texture_tint[0];
			}
			else if (effector->destination_type == _hud_multitexture_overlay_effector_type_horizontal_offset)
			{
				parameters.map_offset[0]->x += dest_value;
			}
			else if (effector->destination_type == _hud_multitexture_overlay_effector_type_vertical_offset)
			{
				parameters.map_offset[0]->y += dest_value;
			}
			else if (effector->destination_type == _hud_multitexture_overlay_effector_type_alpha)
			{
				texture_fade[0] = dest_value;
				parameters.map_fade[0] = &texture_fade[0];
				match_assert(THIS_FILE, 1152, dest_value>=0.0f && dest_value<=1.0f);
			}
			break;
		case _hud_multitexture_overlay_effector_destination_secondary_map:
			if (effector->destination_type == _hud_multitexture_overlay_effector_type_tint)
			{
				texture_tint[1] = dest_color;
				parameters.map_tint[1][0] = &texture_tint[1];
			}
			else if (effector->destination_type == _hud_multitexture_overlay_effector_type_horizontal_offset)
			{
				parameters.map_offset[1]->x += dest_value;
			}
			else if (effector->destination_type == _hud_multitexture_overlay_effector_type_vertical_offset)
			{
				parameters.map_offset[1]->y += dest_value;
			}
			else if (effector->destination_type == _hud_multitexture_overlay_effector_type_alpha)
			{
				texture_fade[1] = dest_value;
				parameters.map_fade[1] = &texture_fade[1];
				match_assert(THIS_FILE, 1175, dest_value>=0.0f && dest_value<=1.0f);
			}
			break;
		case _hud_multitexture_overlay_effector_destination_tertiary_map:
			if (effector->destination_type == _hud_multitexture_overlay_effector_type_tint)
			{
				texture_tint[2] = dest_color;
				parameters.map_tint[2][0] = &texture_tint[2];
			}
			else if (effector->destination_type == _hud_multitexture_overlay_effector_type_horizontal_offset)
			{
				parameters.map_offset[2]->x += dest_value;
			}
			else if (effector->destination_type == _hud_multitexture_overlay_effector_type_vertical_offset)
			{
				parameters.map_offset[2]->y += dest_value;
			}
			else if (effector->destination_type == _hud_multitexture_overlay_effector_type_alpha)
			{
				texture_fade[2] = dest_value;
				parameters.map_fade[2] = &texture_fade[2];
				match_assert(THIS_FILE, 1198, dest_value>=0.0f && dest_value<=1.0f);
			}
			break;
		}
	}

	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
}
