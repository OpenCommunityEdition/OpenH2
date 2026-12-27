#ifndef __RASTERIZER_LENS_FLARES_H__
#define __RASTERIZER_LENS_FLARES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_occlusion.h"

/* ---------- prototypes */

/* attachment_type is an e_rasterizer_occlusion_attachment_type */
bool rasterizer_lens_flare_submit(long lens_flare_index, bool first_person, long attachment_type, long attachment_index, long marker_index, real_point3d const *position, real_vector3d const *forward, real_rgb_color const *external_color, real brightness_scale, real function_input, real marker_scale);
void rasterizer_lens_flares_clear_for_object(long object_index);
void rasterizer_lens_flares_submit_occlusion_tests(void);
void rasterizer_lens_flares_clear_for_frame(void);
long rasterizer_lens_flares_draw(long rasterizer_target);
long rasterizer_sun_glows_occlude(long rasterizer_target);
long rasterizer_sun_glows_draw(long rasterizer_target);
void rasterizer_lens_flares_initialize_for_new_map(void);
void rasterizer_lens_flares_dispose_from_old_map(void);

#endif // __RASTERIZER_LENS_FLARES_H__
