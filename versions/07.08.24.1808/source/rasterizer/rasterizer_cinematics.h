#ifndef __RASTERIZER_CINEMATICS_H__
#define __RASTERIZER_CINEMATICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- constants */

enum
{
	k_cinematic_bloom_layer_count = 4
};

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- types */

struct rasterizer_screen_effect_parameters_OLD
{
	short convolution_extra_passes;
	short convolution_type;
	real convolution_radius;
	bitmap_data const *convolution_mask;
	bool mirror_horizontal;
	bool mirror_vertical;
	bool enabled;
	real filter_light_enhancement_intensity;
	real filter_desaturation_intensity;
	real_rgb_color filter_desaturation_tint;
	bool filter_desaturation_is_additive;
	bool filter_light_enhancement_uses_convolution_mask;
	bool filter_desaturation_uses_convolution_mask;
	bool video_on;
	short video_overbright_mode;
	bitmap_data const *video_scanline_map;
	real video_noise_intensity;
	real video_noise_map_scale;
	bitmap_data const *video_noise_map;
	bool depth_of_field_enabled;
	real depth_of_field_separation_distance;
	real depth_of_field_near_blur;
	real depth_of_field_far_blur;
	real bloom_size;
	real bloom_layer_intensities[k_cinematic_bloom_layer_count];
	real_rgb_color bloom_layer_tints[k_cinematic_bloom_layer_count];
	long bloom_unknown;
	real bloom_layer_unknown[k_cinematic_bloom_layer_count - 1];
	bool crossfade_capture;
	real crossfade_amount;
	real crossfade_exponent;
};

/* ---------- prototypes */

void rasterizer_cinematics_clear(void);
void rasterizer_set_near_clip_distance(real near_clip_distance);
void rasterizer_script_screen_effect_set_value(short index, real value);
void rasterizer_screen_effect_start(bool clear);
void rasterizer_screen_effect_set_depth_of_field(real separation_distance, real near_blur_lower_bound, real near_blur_upper_bound, real near_blur_time, real far_blur_lower_bound, real far_blur_upper_bound, real far_blur_time);
void rasterizer_screen_effect_set_crossfade(real crossfade_time);
void rasterizer_screen_effect_set_crossfade2(real crossfade_time, real crossfade_exponent);
void rasterizer_screen_effect_stop(void);
void rasterizer_set_far_clip_distance(real far_clip_distance);
void rasterizer_set_cinematic_environment_map_attenuation(real attenuation_lower_bound, real attenuation_upper_bound, real attenuation_time);
void rasterizer_set_cinematic_environment_map_bitmap(long bitmap_index);
void rasterizer_reset_cinematic_environment_map_bitmap(void);
void rasterizer_set_cinematic_environment_map_tint(real perpendicular_red, real perpendicular_green, real perpendicular_blue, real perpendicular_brightness, real parallel_red, real parallel_green, real parallel_blue, real parallel_brightness);
void rasterizer_reset_cinematic_environment_map_tint(void);
void rasterizer_set_cinematic_layer(long layer_index, real value, real time);
void rasterizer_cinematics_set_gamma_power(real gamma_power);
void rasterizer_cinematics_initialize(void);
void rasterizer_cinematics_initialize_for_new_map(void);
void rasterizer_cinematics_dispose_from_old_map(void);
void rasterizer_cinematics_dispose(void);
void rasterizer_screen_effect_crossfade_capture_complete(void);
rasterizer_screen_effect_parameters_OLD const *rasterizer_screen_effect_get_cinematic_parameters(rasterizer_screen_effect_parameters_OLD const *parameters);
real rasterizer_cinematices_globals_get_gamma_power(void);
real rasterizer_get_near_clip_distance(void);
real rasterizer_get_far_clip_distance(void);

#endif // __RASTERIZER_CINEMATICS_H__
