#ifndef __RASTERIZER_XBOX_SHADERS_H__
#define __RASTERIZER_XBOX_SHADERS_H__
#pragma once

/* ---------- types */

union real_vector2d;
struct tag_block;

/* ---------- prototypes */

bool rasterizer_shader_draw_geometry(long shader_index, long shader_pass_index, bool transparent, long primitive_type, long vertex_count, real_vector2d const *texture_scale, word const *indices, long index_count);
bool rasterizer_shader_draw(long shader_index, tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, bool transparent, long primitive_type, long vertex_count, real_vector2d const *texture_scale, word const *indices, long index_count);

#endif // __RASTERIZER_XBOX_SHADERS_H__
