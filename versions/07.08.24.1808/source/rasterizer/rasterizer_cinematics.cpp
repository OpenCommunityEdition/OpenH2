/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_cinematics.cpp"

enum
{
	k_script_screen_effect_value_count = 4,
	k_cinematic_layer_count = 32
};

/* ---------- types */

struct s_rasterizer_cinematic_globals
{
	rasterizer_screen_effect_parameters_OLD parameters;
	bool has_control;
	bool initialized;
	real convolution_radius[2];
	real convolution_time[2];
	real filter_light_enhancement_intensity[2];
	real filter_desaturation_intensity[2];
	real filter_time[2];
	real depth_of_field_separation_distance;
	real depth_of_field_near_blur[2];
	real depth_of_field_near_blur_time[2];
	real depth_of_field_far_blur[2];
	real depth_of_field_far_blur_time[2];
	real bloom_size[2];
	real bloom_layer_intensities[k_cinematic_bloom_layer_count][2];
	real bloom_time[2];
	real_rgb_color bloom_layer_tints[k_cinematic_bloom_layer_count];
	bool bloom_layer_tint_modulated[k_cinematic_bloom_layer_count];
	long bloom_unknown;
	real bloom_layer_unknown[k_cinematic_bloom_layer_count - 1];
	bool crossfade_pending;
	real crossfade_exponent;
	real crossfade_time[2];
	real script_values[k_script_screen_effect_value_count];
	real near_clip_distance;
	real far_clip_distance;
	bool environment_map_attenuation_enabled;
	real environment_map_attenuation[2];
	real environment_map_attenuation_time[2];
	bool environment_map_bitmap_enabled;
	long environment_map_bitmap_index;
	bool environment_map_tint_enabled;
	real environment_map_perpendicular_brightness;
	real_rgb_color environment_map_perpendicular_tint;
	real environment_map_parallel_brightness;
	real_rgb_color environment_map_parallel_tint;
	byte unknown1D8[0x20]; /* 0x1D8 */
	real layer_values[k_cinematic_layer_count][2];
	real layer_times[k_cinematic_layer_count][2];
	real gamma_power;
};

/* ---------- prototypes */

bool rasterizer_cinematic_is_running(void);
bool rasterizer_cinematic_bloom_enabled(void);
real rasterizer_script_screen_effect_get_value(short index);
static void rasterizer_cinematic_modulate_color(bool modulate, real_rgb_color const *color, real intensity, real_rgb_color *result);
real rasterizer_get_default_near_clip_distance(void);
real rasterizer_get_default_far_clip_distance(void);
real rasterizer_get_cinematic_environment_map_attenuation(void);
bool rasterizer_get_cinematic_environment_map_bitmap(long *out_environment_map_bitmap_index);
bool rasterizer_get_cinematic_environment_map_tint(real_rgb_color *out_perpendicular_tint, real *out_perpendicular_brightness, real_rgb_color *out_parallel_tint, real *out_parallel_brightness);
real rasterizer_get_cinematic_layer(long layer_index);

/* ---------- globals */

static s_rasterizer_cinematic_globals *rasterizer_cinematic_globals;

/* ---------- code */

void rasterizer_cinematics_initialize(void)
{
	rasterizer_cinematic_globals = (s_rasterizer_cinematic_globals *)game_state_malloc("rasterizer cinematics", NULL, sizeof(s_rasterizer_cinematic_globals));
	match_malloc_assert(THIS_FILE, 114, rasterizer_cinematic_globals);
	rasterizer_cinematics_clear();
}

void rasterizer_cinematics_initialize_for_new_map(void)
{
	rasterizer_cinematics_clear();
}

void rasterizer_cinematics_dispose_from_old_map(void)
{
}

void rasterizer_cinematics_dispose(void)
{
	rasterizer_cinematic_globals = NULL;
}

void rasterizer_cinematics_clear(void)
{
	if (rasterizer_cinematic_globals)
	{
		csmemset(rasterizer_cinematic_globals, 0, sizeof(s_rasterizer_cinematic_globals));
		rasterizer_cinematic_globals->script_values[0] = 1.0f;
		rasterizer_cinematic_globals->script_values[1] = 1.0f;
		rasterizer_cinematic_globals->script_values[2] = 1.0f;
		rasterizer_cinematic_globals->script_values[3] = 1.0f;
		rasterizer_cinematic_globals->gamma_power = 1.0f;
	}
}

bool rasterizer_cinematic_is_running(void)
{
	bool running = false;

	if (rasterizer_cinematic_globals)
	{
		rasterizer_screen_effect_parameters_OLD const *parameters = NULL;

		parameters = rasterizer_screen_effect_get_cinematic_parameters(parameters);
		if (parameters && (parameters->depth_of_field_enabled || parameters->bloom_layer_intensities[3] > 0.0f || parameters->crossfade_capture || parameters->crossfade_amount > 0.0f))
		{
			running = true;
		}
	}

	return running;
}

bool rasterizer_cinematic_bloom_enabled(void)
{
	bool enabled = false;

	if (rasterizer_cinematic_globals)
	{
		rasterizer_screen_effect_parameters_OLD const *parameters = rasterizer_screen_effect_get_cinematic_parameters(NULL);
		enabled = parameters && parameters->bloom_layer_intensities[3] > 0.0f;
	}

	return enabled;
}

void rasterizer_script_screen_effect_set_value(short index, real value)
{
	if (rasterizer_cinematic_globals && index >= 0 && index < k_script_screen_effect_value_count)
	{
		rasterizer_cinematic_globals->script_values[index] = value;
	}
}

real rasterizer_script_screen_effect_get_value(short index)
{
	real value = 0.0f;

	if (rasterizer_cinematic_globals)
	{
		match_assert(THIS_FILE, 227, rasterizer_cinematic_globals);
		if (index >= 0 && index < k_script_screen_effect_value_count)
		{
			value = rasterizer_cinematic_globals->script_values[index];
		}
	}

	return value;
}

void rasterizer_screen_effect_start(bool clear)
{
	if (rasterizer_cinematic_globals)
	{
		if (clear || !rasterizer_cinematic_globals->initialized)
		{
			csmemset(&rasterizer_cinematic_globals->parameters, 0, sizeof(rasterizer_cinematic_globals->parameters));
			rasterizer_cinematic_globals->initialized = true;
		}
		rasterizer_cinematic_globals->has_control = true;
	}
}

void rasterizer_screen_effect_set_depth_of_field(real separation_distance, real near_blur_lower_bound, real near_blur_upper_bound, real near_blur_time, real far_blur_lower_bound, real far_blur_upper_bound, real far_blur_time)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->depth_of_field_separation_distance = MAX(0.0f, separation_distance);
		if (near_blur_time >= 0.0f)
		{
			rasterizer_cinematic_globals->depth_of_field_near_blur[0] = near_blur_lower_bound;
			rasterizer_cinematic_globals->depth_of_field_near_blur[1] = near_blur_upper_bound;
			rasterizer_cinematic_globals->depth_of_field_near_blur_time[0] = rasterizer_time_get();
			rasterizer_cinematic_globals->depth_of_field_near_blur_time[1] = near_blur_time + rasterizer_cinematic_globals->depth_of_field_near_blur_time[0];
		}
		if (far_blur_time >= 0.0f)
		{
			rasterizer_cinematic_globals->depth_of_field_far_blur[0] = far_blur_lower_bound;
			rasterizer_cinematic_globals->depth_of_field_far_blur[1] = far_blur_upper_bound;
			rasterizer_cinematic_globals->depth_of_field_far_blur_time[0] = rasterizer_time_get();
			rasterizer_cinematic_globals->depth_of_field_far_blur_time[1] = far_blur_time + rasterizer_cinematic_globals->depth_of_field_far_blur_time[0];
		}
	}
}

void rasterizer_screen_effect_stop(void)
{
	if (rasterizer_cinematic_globals)
	{
		csmemset(rasterizer_cinematic_globals, 0, sizeof(s_rasterizer_cinematic_globals));
#ifdef _XBOX
		if (rasterizer_target_is_usable(_rasterizer_target_render_secondary))
		{
			rasterizer_target_deallocate_from_texture_cache(_rasterizer_target_render_secondary);
		}
#endif
	}
}

void rasterizer_screen_effect_set_crossfade(real crossfade_time)
{
	rasterizer_screen_effect_set_crossfade2(crossfade_time, 1.0f);
}

void rasterizer_screen_effect_set_crossfade2(real crossfade_time, real crossfade_exponent)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->crossfade_exponent = crossfade_exponent;
		rasterizer_cinematic_globals->crossfade_time[0] = rasterizer_time_get();
		rasterizer_cinematic_globals->crossfade_time[1] = rasterizer_cinematic_globals->crossfade_time[0] + crossfade_time;

		if (rasterizer_target_is_usable(_rasterizer_target_render_secondary))
		{
			rasterizer_crossfade_capture();
			rasterizer_screen_effect_crossfade_capture_complete();
		}
		else
		{
			rasterizer_screen_effect_stop();
		}
	}
}

void rasterizer_screen_effect_crossfade_capture_complete(void)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->parameters.crossfade_capture = false;
	}
}

rasterizer_screen_effect_parameters_OLD const *rasterizer_screen_effect_get_cinematic_parameters(rasterizer_screen_effect_parameters_OLD const *parameters)
{
	if (rasterizer_cinematic_globals && rasterizer_cinematic_globals->has_control)
	{
		real convolution_t;
		real filter_factor;
		bool kill_convolution;
		bool kill_depth_of_field;

		if (rasterizer_cinematic_globals->convolution_time[1] != rasterizer_cinematic_globals->convolution_time[0])
		{
			convolution_t = _tmpl_PIN<double>((rasterizer_time_get() - rasterizer_cinematic_globals->convolution_time[0]) / (rasterizer_cinematic_globals->convolution_time[1] - rasterizer_cinematic_globals->convolution_time[0]), 0.0f, 1.0f);
		}
		else
		{
			convolution_t = 1.0f;
		}

		if (rasterizer_cinematic_globals->filter_time[1] != rasterizer_cinematic_globals->filter_time[0])
		{
			filter_factor = _tmpl_PIN<double>((rasterizer_time_get() - rasterizer_cinematic_globals->filter_time[0]) / (rasterizer_cinematic_globals->filter_time[1] - rasterizer_cinematic_globals->filter_time[0]), 0.0f, 1.0f);
		}
		else
		{
			filter_factor = 1.0f;
		}

		scalars_interpolate(rasterizer_cinematic_globals->convolution_radius[0], rasterizer_cinematic_globals->convolution_radius[1], convolution_t, &rasterizer_cinematic_globals->parameters.convolution_radius);
		scalars_interpolate_and_clamp_0_to_1(rasterizer_cinematic_globals->filter_light_enhancement_intensity[0], rasterizer_cinematic_globals->filter_light_enhancement_intensity[1], filter_factor, &rasterizer_cinematic_globals->parameters.filter_light_enhancement_intensity);
		scalars_interpolate_and_clamp_0_to_1(rasterizer_cinematic_globals->filter_desaturation_intensity[0], rasterizer_cinematic_globals->filter_desaturation_intensity[1], filter_factor, &rasterizer_cinematic_globals->parameters.filter_desaturation_intensity);

		if (!csmemcmp(&rasterizer_cinematic_globals->parameters.filter_desaturation_tint, global_real_rgb_black, sizeof(real_rgb_color)))
		{
			rasterizer_cinematic_globals->parameters.filter_desaturation_tint = *global_real_rgb_green;
		}

		kill_convolution = rasterizer_cinematic_globals->parameters.convolution_radius <= _real_epsilon;
		if (render_globals.player_window_count > 1)
		{
			error(_error_silent, "### WARNING screen effects can't use convolution outside a cutscene!\r\nmaybe you forgot to turn off the cinematic screen effect?");
			kill_convolution = true;
		}
		if (kill_convolution)
		{
			rasterizer_cinematic_globals->parameters.convolution_radius = 0.0f;
			rasterizer_cinematic_globals->parameters.convolution_type = 0;
			rasterizer_cinematic_globals->parameters.convolution_extra_passes = 0;
		}

		if (rasterizer_cinematic_globals->parameters.filter_light_enhancement_intensity <= _real_epsilon &&
			rasterizer_cinematic_globals->parameters.filter_desaturation_intensity <= _real_epsilon &&
			filter_factor >= 1.0f)
		{
			rasterizer_cinematic_globals->parameters.filter_light_enhancement_intensity = 0.0f;
			rasterizer_cinematic_globals->parameters.filter_desaturation_intensity = 0.0f;
		}

		kill_depth_of_field = false;
		if (rasterizer_cinematic_globals->depth_of_field_near_blur[0] > 0.0f ||
			rasterizer_cinematic_globals->depth_of_field_near_blur[1] > 0.0f ||
			rasterizer_cinematic_globals->depth_of_field_far_blur[0] > 0.0f ||
			rasterizer_cinematic_globals->depth_of_field_far_blur[1] > 0.0f)
		{
			real near_blur_t = 1.0f;
			real near_blur;
			real far_blur_t = 1.0f;
			real far_blur;

			if (rasterizer_cinematic_globals->depth_of_field_near_blur_time[1] != rasterizer_cinematic_globals->depth_of_field_near_blur_time[0])
			{
				near_blur_t = _tmpl_PIN<double>((rasterizer_time_get() - rasterizer_cinematic_globals->depth_of_field_near_blur_time[0]) / (rasterizer_cinematic_globals->depth_of_field_near_blur_time[1] - rasterizer_cinematic_globals->depth_of_field_near_blur_time[0]), 0.0f, 1.0f);
			}
			if (rasterizer_cinematic_globals->depth_of_field_far_blur_time[1] != rasterizer_cinematic_globals->depth_of_field_far_blur_time[0])
			{
				far_blur_t = _tmpl_PIN<double>((rasterizer_time_get() - rasterizer_cinematic_globals->depth_of_field_far_blur_time[0]) / (rasterizer_cinematic_globals->depth_of_field_far_blur_time[1] - rasterizer_cinematic_globals->depth_of_field_far_blur_time[0]), 0.0f, 1.0f);
			}

			scalars_interpolate(rasterizer_cinematic_globals->depth_of_field_near_blur[0], rasterizer_cinematic_globals->depth_of_field_near_blur[1], near_blur_t, &near_blur);
			scalars_interpolate(rasterizer_cinematic_globals->depth_of_field_far_blur[0], rasterizer_cinematic_globals->depth_of_field_far_blur[1], far_blur_t, &far_blur);
			if (near_blur > 0.0f || far_blur > 0.0f)
			{
				rasterizer_cinematic_globals->parameters.depth_of_field_enabled = true;
				rasterizer_cinematic_globals->parameters.depth_of_field_separation_distance = rasterizer_cinematic_globals->depth_of_field_separation_distance;
				rasterizer_cinematic_globals->parameters.depth_of_field_near_blur = near_blur;
				rasterizer_cinematic_globals->parameters.depth_of_field_far_blur = far_blur;
			}
		}
		else
		{
			kill_depth_of_field = true;
		}

		if (rasterizer_cinematic_globals->depth_of_field_near_blur[1] == 0.0f &&
			rasterizer_cinematic_globals->depth_of_field_far_blur[1] == 0.0f &&
			rasterizer_time_get() >= rasterizer_cinematic_globals->depth_of_field_near_blur_time[1] &&
			rasterizer_time_get() >= rasterizer_cinematic_globals->depth_of_field_far_blur_time[1])
		{
			kill_depth_of_field = true;
		}

		if (kill_depth_of_field)
		{
			rasterizer_cinematic_globals->parameters.depth_of_field_enabled = false;
			rasterizer_cinematic_globals->parameters.depth_of_field_separation_distance = 0.0f;
			rasterizer_cinematic_globals->parameters.depth_of_field_near_blur = 0.0f;
			rasterizer_cinematic_globals->parameters.depth_of_field_far_blur = 0.0f;
			rasterizer_cinematic_globals->depth_of_field_separation_distance = 0.0f;
			rasterizer_cinematic_globals->depth_of_field_near_blur[0] = 0.0f;
			rasterizer_cinematic_globals->depth_of_field_near_blur[1] = 0.0f;
			rasterizer_cinematic_globals->depth_of_field_near_blur_time[0] = 0.0f;
			rasterizer_cinematic_globals->depth_of_field_near_blur_time[1] = 0.0f;
			rasterizer_cinematic_globals->depth_of_field_far_blur[0] = 0.0f;
			rasterizer_cinematic_globals->depth_of_field_far_blur[1] = 0.0f;
			rasterizer_cinematic_globals->depth_of_field_far_blur_time[0] = 0.0f;
			rasterizer_cinematic_globals->depth_of_field_far_blur_time[1] = 0.0f;
		}

		if (true)
		{
			real bloom_t = 0.0f;

			if (rasterizer_cinematic_globals->bloom_time[1] != rasterizer_cinematic_globals->bloom_time[0])
			{
				bloom_t = _tmpl_PIN<double>((rasterizer_time_get() - rasterizer_cinematic_globals->bloom_time[0]) / (rasterizer_cinematic_globals->bloom_time[1] - rasterizer_cinematic_globals->bloom_time[0]), 0.0f, 1.0f);
			}

			scalars_interpolate(rasterizer_cinematic_globals->bloom_size[0], rasterizer_cinematic_globals->bloom_size[1], bloom_t, &rasterizer_cinematic_globals->parameters.bloom_size);
			scalars_interpolate(rasterizer_cinematic_globals->bloom_layer_intensities[0][0], rasterizer_cinematic_globals->bloom_layer_intensities[0][1], bloom_t, &rasterizer_cinematic_globals->parameters.bloom_layer_intensities[0]);
			scalars_interpolate(rasterizer_cinematic_globals->bloom_layer_intensities[1][0], rasterizer_cinematic_globals->bloom_layer_intensities[1][1], bloom_t, &rasterizer_cinematic_globals->parameters.bloom_layer_intensities[1]);
			scalars_interpolate(rasterizer_cinematic_globals->bloom_layer_intensities[2][0], rasterizer_cinematic_globals->bloom_layer_intensities[2][1], bloom_t, &rasterizer_cinematic_globals->parameters.bloom_layer_intensities[2]);
			scalars_interpolate(rasterizer_cinematic_globals->bloom_layer_intensities[3][0], rasterizer_cinematic_globals->bloom_layer_intensities[3][1], bloom_t, &rasterizer_cinematic_globals->parameters.bloom_layer_intensities[3]);

			if (true)
			{
				rasterizer_cinematic_modulate_color(rasterizer_cinematic_globals->bloom_layer_tint_modulated[0], &rasterizer_cinematic_globals->bloom_layer_tints[0], rasterizer_cinematic_globals->parameters.bloom_layer_intensities[0], &rasterizer_cinematic_globals->parameters.bloom_layer_tints[0]);
				rasterizer_cinematic_modulate_color(rasterizer_cinematic_globals->bloom_layer_tint_modulated[1], &rasterizer_cinematic_globals->bloom_layer_tints[1], rasterizer_cinematic_globals->parameters.bloom_layer_intensities[1], &rasterizer_cinematic_globals->parameters.bloom_layer_tints[1]);
				rasterizer_cinematic_modulate_color(rasterizer_cinematic_globals->bloom_layer_tint_modulated[2], &rasterizer_cinematic_globals->bloom_layer_tints[2], rasterizer_cinematic_globals->parameters.bloom_layer_intensities[2], &rasterizer_cinematic_globals->parameters.bloom_layer_tints[2]);
				rasterizer_cinematic_modulate_color(rasterizer_cinematic_globals->bloom_layer_tint_modulated[3], &rasterizer_cinematic_globals->bloom_layer_tints[3], rasterizer_cinematic_globals->parameters.bloom_layer_intensities[3], &rasterizer_cinematic_globals->parameters.bloom_layer_tints[3]);
				rasterizer_cinematic_globals->parameters.bloom_unknown = rasterizer_cinematic_globals->bloom_unknown;
				rasterizer_cinematic_globals->parameters.bloom_layer_unknown[0] = rasterizer_cinematic_globals->bloom_layer_unknown[0];
				rasterizer_cinematic_globals->parameters.bloom_layer_unknown[1] = rasterizer_cinematic_globals->bloom_layer_unknown[1];
				rasterizer_cinematic_globals->parameters.bloom_layer_unknown[2] = rasterizer_cinematic_globals->bloom_layer_unknown[2];
			}
		}

		if (true)
		{
			real crossfade_t = 0.0f;
			real crossfade_amount = 0.0f;

			if (rasterizer_cinematic_globals->crossfade_time[1] != rasterizer_cinematic_globals->crossfade_time[0])
			{
				crossfade_t = _tmpl_PIN<double>((rasterizer_time_get() - rasterizer_cinematic_globals->crossfade_time[0]) / (rasterizer_cinematic_globals->crossfade_time[1] - rasterizer_cinematic_globals->crossfade_time[0]), 0.0f, 1.0f);
				crossfade_amount = PIN(1.0f - crossfade_t, 0.0f, 1.0f);
			}

			if (crossfade_amount > 0.0f && rasterizer_cinematic_globals->crossfade_pending)
			{
				rasterizer_cinematic_globals->parameters.crossfade_capture = true;
				rasterizer_cinematic_globals->crossfade_pending = false;
			}
			rasterizer_cinematic_globals->parameters.crossfade_amount = crossfade_amount;
			rasterizer_cinematic_globals->parameters.crossfade_exponent = rasterizer_cinematic_globals->crossfade_exponent;
		}

		parameters = &rasterizer_cinematic_globals->parameters;
	}

	return parameters;
}

static void rasterizer_cinematic_modulate_color(bool modulate, real_rgb_color const *color, real intensity, real_rgb_color *result)
{
	match_assert(THIS_FILE, 688, color);
	match_assert(THIS_FILE, 689, result);

	if (modulate)
	{
		result->red = intensity * color->red;
		result->green = intensity * color->green;
		result->blue = intensity * color->blue;
	}
	else
	{
		result->red = intensity;
		result->green = intensity;
		result->blue = intensity;
	}
}

void rasterizer_cinematics_set_gamma_power(real gamma_power)
{
	rasterizer_cinematic_globals->gamma_power = PIN(gamma_power, 0.0f, 5.0f);
}

real rasterizer_cinematices_globals_get_gamma_power(void)
{
	return rasterizer_cinematic_globals->gamma_power;
}

void rasterizer_set_near_clip_distance(real near_clip_distance)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->near_clip_distance = near_clip_distance;
	}
}

real rasterizer_get_near_clip_distance(void)
{
	real near_clip_distance = rasterizer_clip_defaults.z_near;

	if (rasterizer_cinematic_globals && rasterizer_cinematic_globals->near_clip_distance > 0.0f)
	{
		near_clip_distance = rasterizer_cinematic_globals->near_clip_distance;
	}

	return near_clip_distance;
}

void rasterizer_set_far_clip_distance(real far_clip_distance)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->far_clip_distance = far_clip_distance;
	}
}

real rasterizer_get_far_clip_distance(void)
{
	real far_clip_distance = rasterizer_clip_defaults.z_far;

	if (rasterizer_cinematic_globals && rasterizer_cinematic_globals->far_clip_distance > 0.0f)
	{
		far_clip_distance = rasterizer_cinematic_globals->far_clip_distance;
	}

	return far_clip_distance;
}

real rasterizer_get_default_near_clip_distance(void)
{
	return rasterizer_clip_defaults.z_near;
}

real rasterizer_get_default_far_clip_distance(void)
{
	return rasterizer_clip_defaults.z_far;
}

void rasterizer_set_cinematic_environment_map_attenuation(real attenuation_lower_bound, real attenuation_upper_bound, real attenuation_time)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->environment_map_attenuation_enabled = true;
		rasterizer_cinematic_globals->environment_map_attenuation[0] = attenuation_lower_bound;
		rasterizer_cinematic_globals->environment_map_attenuation[1] = attenuation_upper_bound;
		rasterizer_cinematic_globals->environment_map_attenuation_time[0] = rasterizer_time_get();
		rasterizer_cinematic_globals->environment_map_attenuation_time[1] = rasterizer_time_get() + attenuation_time;
	}
}

real rasterizer_get_cinematic_environment_map_attenuation(void)
{
	real attenuation = 1.0f;

	if (rasterizer_cinematic_globals && rasterizer_cinematic_globals->environment_map_attenuation_enabled)
	{
		real attenuation_t = 1.0f;

		if (rasterizer_cinematic_globals->environment_map_attenuation_time[1] != rasterizer_cinematic_globals->environment_map_attenuation_time[0])
		{
			attenuation_t = _tmpl_PIN<double>((rasterizer_time_get() - rasterizer_cinematic_globals->environment_map_attenuation_time[0]) / (rasterizer_cinematic_globals->environment_map_attenuation_time[1] - rasterizer_cinematic_globals->environment_map_attenuation_time[0]), 0.0f, 1.0f);
		}

		scalars_interpolate(rasterizer_cinematic_globals->environment_map_attenuation[0], rasterizer_cinematic_globals->environment_map_attenuation[1], attenuation_t, &attenuation);
		attenuation = MAX(attenuation, 0.0f);
	}

	return attenuation;
}

void rasterizer_set_cinematic_environment_map_bitmap(long bitmap_index)
{
	if (rasterizer_cinematic_globals && bitmap_index != NONE)
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_index);
		match_assert(THIS_FILE, 1108, bitmap_group);

		if (bitmap_group->type == _bitmap_type_cube_map && bitmap_group->bitmaps.count > 0)
		{
			rasterizer_cinematic_globals->environment_map_bitmap_enabled = true;
			rasterizer_cinematic_globals->environment_map_bitmap_index = bitmap_index;
		}
		else
		{
			error(_error_silent, "### ERROR cinematic environment map '%s' isn't a cubemap", tag_name_strip_path(tag_get_name(bitmap_index)));
		}
	}
}

void rasterizer_reset_cinematic_environment_map_bitmap(void)
{
	if (rasterizer_cinematic_globals)
	{
		/* an original bug: false was meant; the reset does not switch the bitmap off */
		rasterizer_cinematic_globals->environment_map_bitmap_enabled = true;
	}
}

bool rasterizer_get_cinematic_environment_map_bitmap(long *out_environment_map_bitmap_index)
{
	bool result = false;

	match_assert(THIS_FILE, 1141, out_environment_map_bitmap_index);

	if (rasterizer_cinematic_globals && rasterizer_cinematic_globals->environment_map_bitmap_enabled)
	{
		*out_environment_map_bitmap_index = rasterizer_cinematic_globals->environment_map_bitmap_index;
		result = true;
	}

	return result;
}

void rasterizer_set_cinematic_environment_map_tint(real perpendicular_red, real perpendicular_green, real perpendicular_blue, real perpendicular_brightness, real parallel_red, real parallel_green, real parallel_blue, real parallel_brightness)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->environment_map_tint_enabled = true;
		rasterizer_cinematic_globals->environment_map_perpendicular_tint.red = perpendicular_red;
		rasterizer_cinematic_globals->environment_map_perpendicular_tint.green = perpendicular_green;
		rasterizer_cinematic_globals->environment_map_perpendicular_tint.blue = perpendicular_blue;
		rasterizer_cinematic_globals->environment_map_perpendicular_brightness = perpendicular_brightness;
		rasterizer_cinematic_globals->environment_map_parallel_tint.red = parallel_red;
		rasterizer_cinematic_globals->environment_map_parallel_tint.green = parallel_green;
		rasterizer_cinematic_globals->environment_map_parallel_tint.blue = parallel_blue;
		rasterizer_cinematic_globals->environment_map_parallel_brightness = parallel_brightness;
	}
}

void rasterizer_reset_cinematic_environment_map_tint(void)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->environment_map_tint_enabled = false;
	}
}

bool rasterizer_get_cinematic_environment_map_tint(real_rgb_color *out_perpendicular_tint, real *out_perpendicular_brightness, real_rgb_color *out_parallel_tint, real *out_parallel_brightness)
{
	bool result = false;

	match_assert(THIS_FILE, 1199, out_perpendicular_tint);
	match_assert(THIS_FILE, 1200, out_perpendicular_brightness);
	match_assert(THIS_FILE, 1201, out_parallel_tint);
	match_assert(THIS_FILE, 1202, out_parallel_brightness);

	if (rasterizer_cinematic_globals && rasterizer_cinematic_globals->environment_map_tint_enabled)
	{
		*out_perpendicular_tint = rasterizer_cinematic_globals->environment_map_perpendicular_tint;
		*out_perpendicular_brightness = rasterizer_cinematic_globals->environment_map_perpendicular_brightness;
		*out_parallel_tint = rasterizer_cinematic_globals->environment_map_parallel_tint;
		*out_parallel_brightness = rasterizer_cinematic_globals->environment_map_parallel_brightness;
		result = true;
	}

	return result;
}

void rasterizer_set_cinematic_layer(long layer_index, real value, real time)
{
	if (rasterizer_cinematic_globals && layer_index >= 0 && layer_index < k_cinematic_layer_count)
	{
		real current_value;

		if (time == 0.0f)
		{
			current_value = value;
		}
		else
		{
			current_value = rasterizer_get_cinematic_layer(layer_index);
		}

		rasterizer_cinematic_globals->layer_values[layer_index][0] = current_value;
		rasterizer_cinematic_globals->layer_values[layer_index][1] = value;
		rasterizer_cinematic_globals->layer_times[layer_index][0] = rasterizer_time_get();
		rasterizer_cinematic_globals->layer_times[layer_index][1] = rasterizer_time_get() + time;
	}
}

real rasterizer_get_cinematic_layer(long layer_index)
{
	real layer = 0.0f;

	if (rasterizer_cinematic_globals && layer_index >= 0 && layer_index < k_cinematic_layer_count)
	{
		real layer_t = 0.0f;

		if (rasterizer_cinematic_globals->layer_times[layer_index][1] != rasterizer_cinematic_globals->layer_times[layer_index][0])
		{
			layer_t = _tmpl_PIN<double>((rasterizer_time_get() - rasterizer_cinematic_globals->layer_times[layer_index][0]) / (rasterizer_cinematic_globals->layer_times[layer_index][1] - rasterizer_cinematic_globals->layer_times[layer_index][0]), 0.0f, 1.0f);
		}

		scalars_interpolate(rasterizer_cinematic_globals->layer_values[layer_index][0], rasterizer_cinematic_globals->layer_values[layer_index][1], layer_t, &layer);
		layer = PIN(layer, 0.0f, 1.0f);
	}

	return layer;
}
