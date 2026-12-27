#ifndef __RASTERIZER_CINEMATICS_H__
#define __RASTERIZER_CINEMATICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- constants */

enum
{
	_rasterizer_screen_effect_convolution_type_none = 0,
	_rasterizer_screen_effect_convolution_type_blur,
	_rasterizer_screen_effect_convolution_type_warp,
	NUMBER_OF_RASTERIZER_SCREEN_EFFECT_CONVOLUTION_TYPES
};

enum
{
	_rasterizer_screen_effect_video_overbright_mode_none = 0,
	_rasterizer_screen_effect_video_overbright_mode_2x,
	_rasterizer_screen_effect_video_overbright_mode_4x,
	NUMBER_OF_RASTERIZER_SCREEN_EFFECT_VIDEO_OVERBRIGHT_MODES
};

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- types */

enum
{
	k_cinematic_bloom_layer_count = 4
};

struct rasterizer_screen_effect_parameters
{
	short convolution_extra_passes;
	short convolution_type;
	real convolution_radius;
	bitmap_data const *convolution_mask;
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
	real bloom_layer_unknown[k_cinematic_bloom_layer_count];
	bool crossfade_capture;
	real crossfade_amount;
	real crossfade_exponent;
};

struct rasterizer_screen_effect_bloom_parameters
{
	real diffuse;
	real specular;
	real emissive;
};

/* ---------- prototypes */

void rasterizer_cinematics_clear(void);
void rasterizer_set_near_clip_distance(real near_clip_distance);
void rasterizer_script_screen_effect_set_value(short index, real value);
void rasterizer_screen_effect_start(bool clear);
void rasterizer_screen_effect_set_depth_of_field(real separation_distance, real near_blur_lower_bound, real near_blur_upper_bound, real near_blur_time, real far_blur_lower_bound, real far_blur_upper_bound, real far_blur_time);
void rasterizer_screen_effect_stop(void);
void rasterizer_set_far_clip_distance(real far_clip_distance);
void rasterizer_set_cinematic_environment_map_attenuation(real attenuation_lower_bound, real attenuation_upper_bound, real attenuation_time);
void rasterizer_set_cinematic_environment_map_bitmap(long bitmap_index);
void rasterizer_reset_cinematic_environment_map_bitmap(void);
void rasterizer_set_cinematic_environment_map_tint(real perpendicular_red, real perpendicular_green, real perpendicular_blue, real perpendicular_brightness, real parallel_red, real parallel_green, real parallel_blue, real parallel_brightness);
void rasterizer_reset_cinematic_environment_map_tint(void);
void rasterizer_set_cinematic_layer(long layer_index, real value, real time);
void rasterizer_cinematics_initialize(void);
void rasterizer_cinematics_initialize_for_new_map(void);
void rasterizer_cinematics_dispose_from_old_map(void);
void rasterizer_cinematics_dispose(void);
rasterizer_screen_effect_parameters const *rasterizer_screen_effect_get_cinematic_parameters(rasterizer_screen_effect_parameters const *parameters);
real rasterizer_get_near_clip_distance(void);
real rasterizer_get_far_clip_distance(void);
real rasterizer_script_screen_effect_get_value(short index);
void rasterizer_screen_effect_set_convolution(short convolution_extra_passes, short convolution_type, real convolution_radius_lower_bound, real convolution_radius_upper_bound, real convolution_time);
void rasterizer_screen_effect_set_filter(real filter_light_enhancement_intensity_lower_bound, real filter_light_enhancement_intensity_upper_bound, real filter_desaturation_intensity_lower_bound, real filter_desaturation_intensity_upper_bound, bool filter_desaturation_is_additive, real filter_time);
void rasterizer_screen_effect_set_filter_desaturation_tint(real red, real green, real blue);
void rasterizer_screen_effect_set_video(short video_overbright_mode, real video_noise_intensity);
void rasterizer_screen_effect_bloom(real bloom_diffuse, real bloom_specular, real bloom_emissive, real bloom_time);
void rasterizer_screen_effect_get_bloom_parameters(rasterizer_screen_effect_bloom_parameters *parameters);
real rasterizer_get_cinematic_environment_map_attenuation(void);
bool rasterizer_get_cinematic_environment_map_bitmap(long *out_environment_map_bitmap_index);
bool rasterizer_get_cinematic_environment_map_tint(real_rgb_color *out_perpendicular_tint, real *out_perpendicular_brightness, real_rgb_color *out_parallel_tint, real *out_parallel_brightness);
real rasterizer_get_cinematic_layer(long layer_index);

#endif // __RASTERIZER_CINEMATICS_H__
