/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_cinematics.cpp"

enum
{
	k_script_screen_effect_value_count = 4,
	k_cinematic_layer_count = 32
};

/* ---------- types */

struct s_rasterizer_cinematic_globals
{
	rasterizer_screen_effect_parameters parameters;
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
	real bloom_diffuse[2];
	real bloom_specular[2];
	real bloom_emissive[2];
	real bloom_time[2];
	real layer_values[k_cinematic_layer_count][2];
	real layer_times[k_cinematic_layer_count][2];
};

/* ---------- prototypes */

static real rasterizer_cinematics_time(void);

/* ---------- globals */

static s_rasterizer_cinematic_globals *rasterizer_cinematic_globals;

/* ---------- code */

void rasterizer_cinematics_initialize(void)
{
#ifdef _XBOX
	rasterizer_cinematic_globals = (s_rasterizer_cinematic_globals *)game_state_malloc("rasterizer cinematics", NULL, sizeof(s_rasterizer_cinematic_globals));
	match_assert(THIS_FILE, 95, rasterizer_cinematic_globals);
	rasterizer_cinematics_clear();
#else
	rasterizer_cinematic_globals = NULL;
#endif // _XBOX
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
	}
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
		match_assert(THIS_FILE, 165, rasterizer_cinematic_globals);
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

void rasterizer_screen_effect_set_convolution(short convolution_extra_passes, short convolution_type, real convolution_radius_lower_bound, real convolution_radius_upper_bound, real convolution_time)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->parameters.video_on = false;
		rasterizer_cinematic_globals->parameters.video_overbright_mode = _rasterizer_screen_effect_video_overbright_mode_none;
		rasterizer_cinematic_globals->parameters.video_scanline_map = NULL;
		rasterizer_cinematic_globals->parameters.video_noise_intensity = 0.0f;
		rasterizer_cinematic_globals->parameters.video_noise_map_scale = 0.0f;
		rasterizer_cinematic_globals->parameters.video_noise_map = NULL;
		rasterizer_cinematic_globals->parameters.convolution_extra_passes = convolution_extra_passes;
		rasterizer_cinematic_globals->parameters.convolution_type = convolution_type;
		rasterizer_cinematic_globals->convolution_radius[0] = convolution_radius_lower_bound;
		rasterizer_cinematic_globals->convolution_radius[1] = convolution_radius_upper_bound;
		rasterizer_cinematic_globals->convolution_time[0] = rasterizer_cinematics_time();
		rasterizer_cinematic_globals->convolution_time[1] = rasterizer_cinematic_globals->convolution_time[0] + convolution_time;
	}
}

static real rasterizer_cinematics_time(void)
{
	real time = 0.0f;

	if (game_in_progress())
	{
		time = (real)game_time_get() / TICKS_PER_SECOND;
	}

	return time;
}

void rasterizer_screen_effect_set_filter(real filter_light_enhancement_intensity_lower_bound, real filter_light_enhancement_intensity_upper_bound, real filter_desaturation_intensity_lower_bound, real filter_desaturation_intensity_upper_bound, bool filter_desaturation_is_additive, real filter_time)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->parameters.video_on = false;
		rasterizer_cinematic_globals->parameters.video_overbright_mode = _rasterizer_screen_effect_video_overbright_mode_none;
		rasterizer_cinematic_globals->parameters.video_scanline_map = NULL;
		rasterizer_cinematic_globals->parameters.video_noise_intensity = 0.0f;
		rasterizer_cinematic_globals->parameters.video_noise_map_scale = 0.0f;
		rasterizer_cinematic_globals->parameters.video_noise_map = NULL;
		rasterizer_cinematic_globals->filter_light_enhancement_intensity[0] = filter_light_enhancement_intensity_lower_bound;
		rasterizer_cinematic_globals->filter_light_enhancement_intensity[1] = filter_light_enhancement_intensity_upper_bound;
		rasterizer_cinematic_globals->filter_desaturation_intensity[0] = filter_desaturation_intensity_lower_bound;
		rasterizer_cinematic_globals->filter_desaturation_intensity[1] = filter_desaturation_intensity_upper_bound;
		rasterizer_cinematic_globals->filter_time[0] = rasterizer_cinematics_time();
		rasterizer_cinematic_globals->filter_time[1] = rasterizer_cinematic_globals->filter_time[0] + filter_time;
		rasterizer_cinematic_globals->parameters.filter_desaturation_is_additive = filter_desaturation_is_additive;
		rasterizer_cinematic_globals->parameters.filter_light_enhancement_uses_convolution_mask = false;
		rasterizer_cinematic_globals->parameters.filter_desaturation_uses_convolution_mask = false;
	}
}

void rasterizer_screen_effect_set_filter_desaturation_tint(real red, real green, real blue)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->parameters.filter_desaturation_tint.red = red;
		rasterizer_cinematic_globals->parameters.filter_desaturation_tint.green = green;
		rasterizer_cinematic_globals->parameters.filter_desaturation_tint.blue = blue;
	}
}

void rasterizer_screen_effect_set_video(short video_overbright_mode, real video_noise_intensity)
{
	if (rasterizer_cinematic_globals)
	{
		match_assert(THIS_FILE, 276, global_rasterizer_data);

		if (global_rasterizer_data->screen_effect_video_scanline_map.index != NONE && global_rasterizer_data->screen_effect_video_noise_map.index != NONE)
		{
			csmemset(&rasterizer_cinematic_globals->parameters, 0, sizeof(rasterizer_cinematic_globals->parameters));
			rasterizer_cinematic_globals->convolution_radius[0] = 0.0f;
			rasterizer_cinematic_globals->convolution_radius[1] = 0.0f;
			rasterizer_cinematic_globals->convolution_time[0] = 0.0f;
			rasterizer_cinematic_globals->convolution_time[1] = 0.0f;
			rasterizer_cinematic_globals->filter_light_enhancement_intensity[0] = 0.0f;
			rasterizer_cinematic_globals->filter_light_enhancement_intensity[1] = 0.0f;
			rasterizer_cinematic_globals->filter_desaturation_intensity[0] = 0.0f;
			rasterizer_cinematic_globals->filter_desaturation_intensity[1] = 0.0f;
			rasterizer_cinematic_globals->filter_time[0] = 0.0f;
			rasterizer_cinematic_globals->filter_time[1] = 0.0f;
			rasterizer_cinematic_globals->parameters.video_on = true;
			rasterizer_cinematic_globals->parameters.video_overbright_mode = video_overbright_mode;
			rasterizer_cinematic_globals->parameters.video_scanline_map = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(global_rasterizer_data->screen_effect_video_scanline_map.index)->bitmaps, 0, bitmap_data);
			rasterizer_cinematic_globals->parameters.video_noise_intensity = video_noise_intensity;
			rasterizer_cinematic_globals->parameters.video_noise_map_scale = 1.0f;
			rasterizer_cinematic_globals->parameters.video_noise_map = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(global_rasterizer_data->screen_effect_video_noise_map.index)->bitmaps, 0, bitmap_data);
		}
		else
		{
			error(_error_silent, "### ERROR cinematics failed to set video mode; global bitmaps are not set");
		}
	}
}

void rasterizer_screen_effect_set_depth_of_field(real separation_distance, real near_blur_lower_bound, real near_blur_upper_bound, real near_blur_time, real far_blur_lower_bound, real far_blur_upper_bound, real far_blur_time)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->depth_of_field_separation_distance = MAX(0.0f, separation_distance);
		if (near_blur_time > 0.0f)
		{
			rasterizer_cinematic_globals->depth_of_field_near_blur[0] = PIN(near_blur_lower_bound, 0.0f, 1.0f);
			rasterizer_cinematic_globals->depth_of_field_near_blur[1] = PIN(near_blur_upper_bound, 0.0f, 1.0f);
			rasterizer_cinematic_globals->depth_of_field_near_blur_time[0] = rasterizer_cinematics_time();
			rasterizer_cinematic_globals->depth_of_field_near_blur_time[1] = near_blur_time + rasterizer_cinematic_globals->depth_of_field_near_blur_time[0];
		}
		if (far_blur_time > 0.0f)
		{
			rasterizer_cinematic_globals->depth_of_field_far_blur[0] = PIN(far_blur_lower_bound, 0.0f, 1.0f);
			rasterizer_cinematic_globals->depth_of_field_far_blur[1] = PIN(far_blur_upper_bound, 0.0f, 1.0f);
			rasterizer_cinematic_globals->depth_of_field_far_blur_time[0] = rasterizer_cinematics_time();
			rasterizer_cinematic_globals->depth_of_field_far_blur_time[1] = far_blur_time + rasterizer_cinematic_globals->depth_of_field_far_blur_time[0];
		}
	}
}

void rasterizer_screen_effect_stop(void)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->has_control = false;
	}
}

void rasterizer_screen_effect_bloom(real bloom_diffuse, real bloom_specular, real bloom_emissive, real bloom_time)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->bloom_diffuse[0] = rasterizer_cinematic_globals->bloom_diffuse[1];
		rasterizer_cinematic_globals->bloom_specular[0] = rasterizer_cinematic_globals->bloom_specular[1];
		rasterizer_cinematic_globals->bloom_emissive[0] = rasterizer_cinematic_globals->bloom_emissive[1];
		rasterizer_cinematic_globals->bloom_diffuse[1] = bloom_diffuse;
		rasterizer_cinematic_globals->bloom_specular[1] = bloom_specular;
		rasterizer_cinematic_globals->bloom_emissive[1] = bloom_emissive;
		rasterizer_cinematic_globals->bloom_time[0] = rasterizer_cinematics_time();
		rasterizer_cinematic_globals->bloom_time[1] = rasterizer_cinematic_globals->bloom_time[0] + bloom_time;
	}
}

void rasterizer_screen_effect_get_bloom_parameters(rasterizer_screen_effect_bloom_parameters *parameters)
{
	match_assert(THIS_FILE, 384, parameters);

	if (rasterizer_cinematic_globals &&
		(rasterizer_cinematic_globals->bloom_diffuse[0] > 0.0f ||
			rasterizer_cinematic_globals->bloom_diffuse[1] > 0.0f ||
			rasterizer_cinematic_globals->bloom_specular[0] > 0.0f ||
			rasterizer_cinematic_globals->bloom_specular[1] > 0.0f ||
			rasterizer_cinematic_globals->bloom_emissive[0] > 0.0f ||
			rasterizer_cinematic_globals->bloom_emissive[1] > 0.0f))
	{
		real bloom_t = 1.0f;

		if (rasterizer_cinematic_globals->bloom_time[1] != rasterizer_cinematic_globals->bloom_time[0])
		{
			bloom_t = PIN((rasterizer_cinematics_time() - rasterizer_cinematic_globals->bloom_time[0]) / (rasterizer_cinematic_globals->bloom_time[1] - rasterizer_cinematic_globals->bloom_time[0]), 0.0f, 1.0f);
		}
		bloom_t = transition_function_evaluate(_transition_function_cosine, bloom_t);
		scalars_interpolate(rasterizer_cinematic_globals->bloom_diffuse[0], rasterizer_cinematic_globals->bloom_diffuse[1], bloom_t, &parameters->diffuse);
		scalars_interpolate(rasterizer_cinematic_globals->bloom_specular[0], rasterizer_cinematic_globals->bloom_specular[1], bloom_t, &parameters->specular);
		scalars_interpolate(rasterizer_cinematic_globals->bloom_emissive[0], rasterizer_cinematic_globals->bloom_emissive[1], bloom_t, &parameters->emissive);
	}
	else
	{
		parameters->diffuse = 0.0f;
		parameters->specular = 0.0f;
		parameters->emissive = 0.0f;
	}
}

rasterizer_screen_effect_parameters const *rasterizer_screen_effect_get_cinematic_parameters(rasterizer_screen_effect_parameters const *parameters)
{
	if (rasterizer_cinematic_globals && rasterizer_cinematic_globals->has_control)
	{
		real convolution_t;
		real filter_factor;
		bool kill_convolution;
		bool kill_depth_of_field;

		if (rasterizer_cinematic_globals->convolution_time[1] != rasterizer_cinematic_globals->convolution_time[0])
		{
			convolution_t = PIN((rasterizer_cinematics_time() - rasterizer_cinematic_globals->convolution_time[0]) / (rasterizer_cinematic_globals->convolution_time[1] - rasterizer_cinematic_globals->convolution_time[0]), 0.0f, 1.0f);
		}
		else
		{
			convolution_t = 1.0f;
		}

		if (rasterizer_cinematic_globals->filter_time[1] != rasterizer_cinematic_globals->filter_time[0])
		{
			filter_factor = PIN((rasterizer_cinematics_time() - rasterizer_cinematic_globals->filter_time[0]) / (rasterizer_cinematic_globals->filter_time[1] - rasterizer_cinematic_globals->filter_time[0]), 0.0f, 1.0f);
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
			real far_blur_t = 1.0f;
			real near_blur;
			real far_blur;

			if (rasterizer_cinematic_globals->depth_of_field_near_blur_time[1] != rasterizer_cinematic_globals->depth_of_field_near_blur_time[0])
			{
				near_blur_t = PIN((rasterizer_cinematics_time() - rasterizer_cinematic_globals->depth_of_field_near_blur_time[0]) / (rasterizer_cinematic_globals->depth_of_field_near_blur_time[1] - rasterizer_cinematic_globals->depth_of_field_near_blur_time[0]), 0.0f, 1.0f);
			}
			if (rasterizer_cinematic_globals->depth_of_field_far_blur_time[1] != rasterizer_cinematic_globals->depth_of_field_far_blur_time[0])
			{
				far_blur_t = PIN((rasterizer_cinematics_time() - rasterizer_cinematic_globals->depth_of_field_far_blur_time[0]) / (rasterizer_cinematic_globals->depth_of_field_far_blur_time[1] - rasterizer_cinematic_globals->depth_of_field_far_blur_time[0]), 0.0f, 1.0f);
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
			rasterizer_cinematics_time() >= rasterizer_cinematic_globals->depth_of_field_near_blur_time[1] &&
			rasterizer_cinematics_time() >= rasterizer_cinematic_globals->depth_of_field_far_blur_time[1])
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

		parameters = &rasterizer_cinematic_globals->parameters;
	}

	return parameters;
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

void rasterizer_set_cinematic_environment_map_attenuation(real attenuation_lower_bound, real attenuation_upper_bound, real attenuation_time)
{
	if (rasterizer_cinematic_globals)
	{
		rasterizer_cinematic_globals->environment_map_attenuation_enabled = true;
		rasterizer_cinematic_globals->environment_map_attenuation[0] = attenuation_lower_bound;
		rasterizer_cinematic_globals->environment_map_attenuation[1] = attenuation_upper_bound;
		rasterizer_cinematic_globals->environment_map_attenuation_time[0] = rasterizer_cinematics_time();
		rasterizer_cinematic_globals->environment_map_attenuation_time[1] = rasterizer_cinematics_time() + attenuation_time;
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
			attenuation_t = PIN((rasterizer_cinematics_time() - rasterizer_cinematic_globals->environment_map_attenuation_time[0]) / (rasterizer_cinematic_globals->environment_map_attenuation_time[1] - rasterizer_cinematic_globals->environment_map_attenuation_time[0]), 0.0f, 1.0f);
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

	match_assert(THIS_FILE, 738, out_environment_map_bitmap_index);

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

	match_assert(THIS_FILE, 796, out_perpendicular_tint);
	match_assert(THIS_FILE, 797, out_perpendicular_brightness);
	match_assert(THIS_FILE, 798, out_parallel_tint);
	match_assert(THIS_FILE, 799, out_parallel_brightness);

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
		rasterizer_cinematic_globals->layer_times[layer_index][0] = rasterizer_cinematics_time();
		rasterizer_cinematic_globals->layer_times[layer_index][1] = rasterizer_cinematics_time() + time;
	}
}

real rasterizer_get_cinematic_layer(long layer_index)
{
	real value = 0.0f;

	if (rasterizer_cinematic_globals && layer_index >= 0 && layer_index < k_cinematic_layer_count)
	{
		real layer_t = 0.0f;

		if (rasterizer_cinematic_globals->layer_times[layer_index][1] != rasterizer_cinematic_globals->layer_times[layer_index][0])
		{
			layer_t = PIN((rasterizer_cinematics_time() - rasterizer_cinematic_globals->layer_times[layer_index][0]) / (rasterizer_cinematic_globals->layer_times[layer_index][1] - rasterizer_cinematic_globals->layer_times[layer_index][0]), 0.0f, 1.0f);
		}

		scalars_interpolate(rasterizer_cinematic_globals->layer_values[layer_index][0], rasterizer_cinematic_globals->layer_values[layer_index][1], layer_t, &value);
		value = PIN(value, 0.0f, 1.0f);
	}

	return value;
}
