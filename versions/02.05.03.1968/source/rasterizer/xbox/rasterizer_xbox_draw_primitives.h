#ifndef __RASTERIZER_XBOX_DRAW_PRIMITIVES_H__
#define __RASTERIZER_XBOX_DRAW_PRIMITIVES_H__
#pragma once

/* ---------- types */

union real_point2d;
union real_rectangle2d;
union real_vector4d;

typedef bool (*fullscreen_quad_callback)(void *data);
typedef bool (*fullscreen_quad_get_register_callback)(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

/* ---------- prototypes */

void rasterizer_draw_fullscreen_quad(real_rectangle2d const *bounds, fullscreen_quad_callback setup, fullscreen_quad_get_register_callback get_register, fullscreen_quad_callback cleanup, void *data);
void rasterizer_fullscreen_quad_set_position(real_rectangle2d const *bounds, real_point2d const *location, real z, real_vector4d *output);
void rasterizer_fullscreen_quad_set_fullscreen_texture(real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output);

#endif // __RASTERIZER_XBOX_DRAW_PRIMITIVES_H__
