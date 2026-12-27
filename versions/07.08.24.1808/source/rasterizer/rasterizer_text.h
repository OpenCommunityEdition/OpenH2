#ifndef __RASTERIZER_TEXT_H__
#define __RASTERIZER_TEXT_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"
#include "math/color_math.h"
#include "rasterizer/rasterizer.h"

/* ---------- forward declarations */

struct bitmap_data;
union point2d;
union real_rgb_color;
union rectangle2d;

/* ---------- prototypes */

void rasterizer_draw_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, char const *string);
void rasterizer_draw_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, char const *string, real_rgb_color const *color);
void rasterizer_draw_utf8_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, char const *string, real_rgb_color const *color);
bitmap_data *rasterizer_text_cache_get_bitmap(void);
void rasterizer_text_flush_hardware_character(long hardware_character_index);
void rasterizer_text_begin(rasterizer_dynamic_screen_geometry_parameters const *parameters);
void rasterizer_text_draw_character(dynamic_screen_vertex const *vertices);
void rasterizer_text_end(void);
void rasterizer_text_draw_and_flush(void);
void rasterizer_draw_wchar_string_lite(rectangle2d const *bounds, wchar_t const *string);
void rasterizer_draw_wchar_string_shader(rectangle2d const *bounds, wchar_t const *string, real scale);
void rasterizer_draw_wchar_string_scaled(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, wchar_t const *string, real scale, real_rgb_color const *color, real_rgb_color const *shadow_color);
void rasterizer_draw_string_lite(rectangle2d const *bounds, char const *string);
void rasterizer_text_cache_flush(void);
bool rasterizer_text_cache_is_initialized(void);
bool rasterizer_text_cache_initialize(void);
void rasterizer_text_cache_dispose(void);

#endif // __RASTERIZER_TEXT_H__
