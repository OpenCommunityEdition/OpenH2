#ifndef __RASTERIZER_XBOX_SHADER_SUBMIT_NEW_H__
#define __RASTERIZER_XBOX_SHADER_SUBMIT_NEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct shader_extern_info;
struct s_shader_pass_postprocess_implementation_new;

/* ---------- prototypes */

void record_shader_submit_info(long shader_index, long layer_index, long level_of_detail, bool shader_changed, bool implementation_changed);
void rasterizer_shader_signal_new_extern_shader(long extern_shader_index);
void rasterizer_shader_signal_new_view(void);
void rasterizer_shader_signal_new_light(void);
void rasterizer_shader_submit_prepare_offscreen_textures(long shader_index, long layer_index);
void rasterizer_shader_signal_new_extern_info(shader_extern_info const *info);
void rasterizer_shader_submit(long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, real lod_screen_pixels);
bool rasterizer_get_shader_level_of_detail(long shader_index, real screen_pixels, long shader_level_of_detail_bias, long *level_of_detail);
void rasterizer_xbox_setup_window_level_of_detail_constants(void);

#endif // __RASTERIZER_XBOX_SHADER_SUBMIT_NEW_H__
