#ifndef __RASTERIZER_XBOX_SUBMIT_H__
#define __RASTERIZER_XBOX_SUBMIT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The classification of a vertex shader that is used for a kind of vertices. */
enum e_vertex_shader_class
{
	_vertex_shader_class_worldspace = 0,
	_vertex_shader_class_rigid,
	_vertex_shader_class_rigid_boned,
	_vertex_shader_class_skinned_1_node,
	_vertex_shader_class_skinned_2_nodes,
	_vertex_shader_class_skinned_3_nodes,
	_vertex_shader_class_skinned_4_nodes,
	_vertex_shader_class_particle,
	_vertex_shader_class_particle_axis_aligned
};

/* ---------- forward declarations */

struct rasterizer_vertex_buffer;
struct rasterizer_vertex_declaration;
struct pixel_shader;
struct D3DBaseTexture;
struct D3DSurface;
struct D3DVertexBuffer;
struct _D3DVIEWPORT8;

/* ---------- prototypes */

bool rasterizer_submit_indices(unsigned long type, word const *indices, long index_count, long shader_index);
void rasterizer_synchronize_textures(void);
bool rasterizer_submit_vertex_shader(short vertex_shader_index);
void rasterizer_submit_vertex_buffer(rasterizer_vertex_buffer const *vertex_buffer);
bool rasterizer_submit_texture(unsigned long stage, D3DBaseTexture *texture);
bool rasterizer_submit_vertex_shader_constant(long register_index, void const *data, unsigned long count);
void rasterizer_submit_initialize(void);
bool rasterizer_submit_pixel_shader(struct pixel_shader *pixel_shader);
bool rasterizer_submit_render_target(D3DSurface const *target, D3DSurface const *z_stencil, bool tiled);
void rasterizer_submit_stream_and_declaration(D3DVertexBuffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration);
void vertex_shader_lruv_delete_block_proc(long block_index);
bool vertex_shader_lruv_locked_block_proc(long block_index);
bool rasterizer_submit_primitive(unsigned long type, short start_vertex, long primitive_count);
bool rasterizer_submit_vertex_shader_code(short vertex_shader_index);
bool rasterizer_submit_viewport(_D3DVIEWPORT8 *viewport);
void rasterizer_submit_declaration(rasterizer_vertex_declaration const *declaration, long stream_index);

#endif // __RASTERIZER_XBOX_SUBMIT_H__
