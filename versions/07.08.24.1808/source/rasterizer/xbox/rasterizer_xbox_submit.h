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

struct geometry_compression_info;
struct geometry_part;
struct geometry_section;
struct geometry_section_info;
struct rasterizer_vertex_buffer;
struct rasterizer_vertex_declaration;
struct pixel_shader;
struct D3DBaseTexture;
struct D3DSurface;
struct D3DVertexBuffer;

/* ---------- prototypes */

#ifdef _XBOX
bool rasterizer_set_vertex_shader_and_streams(long vertex_shader_index, geometry_section_info const *section_info, geometry_section const *section, geometry_part const *part, rasterizer_vertex_buffer const *vertex_buffer0, rasterizer_vertex_buffer const *vertex_buffer1, rasterizer_vertex_buffer const *vertex_buffer2);
void rasterizer_submit_geometry_decompression(unsigned long compression_flags, geometry_compression_info const *compression_info);
bool rasterizer_submit_indices(unsigned long type, word const *indices, long index_count, long shader_index);
void rasterizer_submit_vertex_declaration(long vertex_declaration_index);
void rasterizer_synchronize_textures(void);
unsigned long rasterizer_submit_vertex_shader(long vertex_shader_index, long vertex_shader_class);
unsigned long rasterizer_submit_geometry_vertex_shader(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex);
void rasterizer_submit_vertex_buffer(rasterizer_vertex_buffer const *vertex_buffer);
bool rasterizer_submit_texture(unsigned long stage, D3DBaseTexture *texture);
bool rasterizer_submit_vertex_shader_constant(long register_index, void const *data, unsigned long count);
void rasterizer_submit_initialize(void);
long rasterizer_get_vertex_shader_class(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex);
void rasterizer_submit_hardcoded_vertex_shader(long vertex_shader_index);
bool rasterizer_submit_pixel_shader(struct pixel_shader *pixel_shader);
bool rasterizer_submit_render_target(D3DSurface const *target, D3DSurface const *z_stencil, bool tiled);
void rasterizer_submit_stream_and_declaration(D3DVertexBuffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration);
#else
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#endif

#endif // __RASTERIZER_XBOX_SUBMIT_H__
