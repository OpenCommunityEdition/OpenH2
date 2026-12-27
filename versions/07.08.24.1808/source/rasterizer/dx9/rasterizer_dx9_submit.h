#ifndef __RASTERIZER_DX9_SUBMIT_H__
#define __RASTERIZER_DX9_SUBMIT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/dx9/d3d9_interfaces.h"

/* ---------- constants */

/* For rasterizer_submit_render_target: leaves that surface as it is. */
#define k_rasterizer_submit_unchanged ((void const *)NONE)

/* ---------- forward declarations */

struct geometry_compression_info;
struct geometry_part;
struct geometry_section;
struct geometry_section_info;
struct pixel_shader;
struct rasterizer_vertex_buffer;
struct rasterizer_vertex_declaration;

/* ---------- prototypes */

/* rasterizer_dx9_submit.cpp */
void rasterizer_submit_initialize(void);
bool rasterizer_submit_indices(long type, long hardware_format, long start, long index_count, long min_vertex, long max_vertex, long shader_index);
bool rasterizer_submit_primitive(long type, short start_vertex, long primitive_count);
bool rasterizer_set_vertex_shader_and_streams(long vertex_shader_index, geometry_section_info const *section_info, geometry_section const *section, geometry_part const *part, rasterizer_vertex_buffer const *vertex_buffer0, rasterizer_vertex_buffer const *vertex_buffer1, rasterizer_vertex_buffer const *vertex_buffer2);
long rasterizer_get_vertex_shader_class(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex);
void rasterizer_submit_geometry_vertex_shader(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex);
void rasterizer_submit_vertex_shader(long vertex_shader_index, long vertex_shader_class);
void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index);
void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index, long geometry_classification, long max_nodes_per_vertex);
void rasterizer_submit_hardcoded_vertex_shader(long vertex_shader_index);
void rasterizer_submit_disable_streams(void);
void rasterizer_submit_disable_indices(void);
void rasterizer_submit_disable_textures(void);
bool rasterizer_submit_pixel_shader(struct pixel_shader *pixel_shader);
bool rasterizer_submit_viewport(D3DVIEWPORT8 const *viewport);
void rasterizer_submit_clear_render_target(void);
bool rasterizer_submit_declaration(rasterizer_vertex_declaration const *declaration, long stream_index);
bool rasterizer_submit_stream_and_declaration(IDirect3DVertexBuffer9 *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration);
bool rasterizer_submit_vertex_buffer(rasterizer_vertex_buffer const *vertex_buffer);
void rasterizer_submit_geometry_decompression(unsigned long compression_flags, geometry_compression_info const *compression_info);
bool rasterizer_submit_vertex_declaration(long vertex_declaration_index);
void rasterizer_submit_stream_and_declaration_flush(void);
bool rasterizer_submit_primitive_up(long type, unsigned long primitive_count, void const *vertex_data, unsigned long vertex_stride);
bool rasterizer_submit_render_target(void const *target, void const *z_stencil, bool tiled);
bool rasterizer_submit_texture(unsigned long stage, IDirect3DBaseTexture9 *texture);
void rasterizer_synchronize_textures(void);
void rasterizer_submit_refresh(void);
void rasterizer_submit_reset(void);

/* rasterizer_dx9_shader_submit_new.cpp */
void rasterizer_shader_submit_reset(void);
void rasterizer_shader_submit_dispose(void);

/* rasterizer_dx9_shader_submit.cpp */
void rasterizer_submit_renderstate(unsigned long state, unsigned long value);
unsigned long rasterizer_get_renderstate(unsigned long state);
void rasterizer_submit_stipple(real stipple_value);
void rasterizer_submit_sampler_state(unsigned long sampler_stage, unsigned long state, unsigned long value);
void rasterizer_shader_submit_refresh(void);
void rasterizer_shader_submit_initialize(void);

/* rasterizer_dx9_vertex_buffers.cpp */
long rasterizer_get_hardware_vertex_format(long type);

/* rasterizer_dx9_targets.cpp */
void rasterizer_targets_dispose(void);
IDirect3DTexture9 *rasterizer_target_get_d3d_texture(long rasterizer_target);
IDirect3DSurface9 *rasterizer_target_get_d3d_surface(long rasterizer_target);
IDirect3DSurface9 *rasterizer_target_get_d3d_surface_mipmap(long rasterizer_target, long mipmap_index);
bool rasterizer_target_get_resolution(long rasterizer_target, long *resolution_x, long *resolution_y);

#endif // __RASTERIZER_DX9_SUBMIT_H__
