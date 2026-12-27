#ifndef __RASTERIZER_VERTEX_TYPES_H__
#define __RASTERIZER_VERTEX_TYPES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum e_rasterizer_vertex_type
{
	_rasterizer_vertex_type_none = 0,
	_rasterizer_vertex_type_rigid,
	_rasterizer_vertex_type_skinned_1_node,
	_rasterizer_vertex_type_skinned_1_node_compressed,
	_rasterizer_vertex_type_skinned_2_nodes,
	_rasterizer_vertex_type_skinned_2_nodes_compressed,
	_rasterizer_vertex_type_skinned_3_nodes,
	_rasterizer_vertex_type_skinned_3_nodes_compressed,
	_rasterizer_vertex_type_skinned_4_nodes,
	_rasterizer_vertex_type_skinned_4_nodes_compressed,
	_rasterizer_vertex_type_skinning_1_node,
	_rasterizer_vertex_type_skinning_2_nodes,
	_rasterizer_vertex_type_skinning_3_nodes,
	_rasterizer_vertex_type_skinning_4_nodes,
	_rasterizer_vertex_type_secondary_isq_select,
	_rasterizer_vertex_type_rigid_dsq_plane,
	_rasterizer_vertex_type_rigid_dsq_plane_compressed,
	_rasterizer_vertex_type_skinned_1_node_dsq_plane,
	_rasterizer_vertex_type_skinned_1_node_dsq_plane_compressed,
	_rasterizer_vertex_type_texcoord,
	_rasterizer_vertex_type_texcoord_compressed,
	_rasterizer_vertex_type_tangent_space,
	_rasterizer_vertex_type_tangent_space_compressed,
	_rasterizer_vertex_type_anisotropic_binormal,
	_rasterizer_vertex_type_anisotropic_binormal_compressed,
	_rasterizer_vertex_type_texcoord_normal,
	_rasterizer_vertex_type_texcoord_normal_compressed,
	_rasterizer_vertex_type_texcoord_tangent_space,
	_rasterizer_vertex_type_texcoord_tangent_space_compressed,

	NUMBER_OF_RASTERIZER_VERTEX_TYPES,

	/* gone in 2007, for code that is not converted yet */
	_rasterizer_vertex_type_rigid_compressed
};

/* ---------- prototypes */

long rasterizer_vertex_get_declaration_from_buffer_index(long vertex_buffer_index, long geometry_classification,
	unsigned long compression_flags, long max_nodes_per_vertex, bool transparent);
long rasterizer_vertex_get_declaration_from_auxiliary_buffer_index(long vertex_buffer_index, long geometry_classification,
	long geometry_subclassification, unsigned long compression_flags, bool transparent);
long rasterizer_vertex_get_type_from_declaration_index(long declaration_index);
byte compress_real_to_int8(real z);
byte compress_real_to_int8_clamp(real z);
short compress_real_to_int16(real z);
short compress_real_to_int16_clamp(real z);
unsigned long compress_real_vector3d_to_int32(real_vector3d const *v);
unsigned long compress_real_vector3d_to_int32_clamp(real_vector3d const *v);

#endif // __RASTERIZER_VERTEX_TYPES_H__
