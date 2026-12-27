#ifndef __RASTERIZER_XBOX_PORN_DOF_H__
#define __RASTERIZER_XBOX_PORN_DOF_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void rasterizer_shadow_blur(void);
void rasterizer_bloom_override_enabled(bool enabled);
void rasterizer_bloom_override_reset(bool reset);
void rasterizer_bloom_override_blur_amount(real blur_amount);
void rasterizer_bloom_override_threshold(real threshold);
void rasterizer_bloom_override_brightness(real brightness);
void rasterizer_bloom_override_box_factor(real box_factor);
void rasterizer_bloom_override_max_factor(real max_factor);
void rasterizer_bloom_override_silver_bullet(bool silver_bullet);
void rasterizer_bloom_override_only(bool only);
void rasterizer_bloom_override_high_res(bool high_res);
void rasterizer_bloom_override_brightness_alpha(real brightness_alpha);
void rasterizer_bloom_override_max_factor_alpha(real max_factor_alpha);
long rasterizer_supablur(real blur_amount, real intensity, real box_factor, long source_target, long scratch_target1, long scratch_target2, long destination_target, bool set_default_pixel_shader, bool full_target, real max_factor, real max_factor_alpha);
long rasterizer_supazoom(long pass_count, real zoom, real constant0, real constant1, long source_target, long scratch_target1, long scratch_target2, long destination_target, bool set_default_pixel_shader, bool full_target, real max_factor);
void rasterizer_depth_of_field(real near_blur, real far_blur, real depth);
void rasterizer_bloom(real blur_amount, real threshold, real brightness, real box_factor, real max_factor, bool silver_bullet, bool only);
void rasterizer_crossfade_capture(void);
void rasterizer_crossfade(real alpha, real exponent);
void rasterizer_bloom_override_globals_initialize(void);
void rasterizer_bloom_override_globals_initialize_for_new_map(void);

#endif // __RASTERIZER_XBOX_PORN_DOF_H__
