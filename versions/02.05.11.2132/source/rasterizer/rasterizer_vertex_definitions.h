#ifndef __RASTERIZER_VERTEX_DEFINITIONS_H__
#define __RASTERIZER_VERTEX_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum e_vertex_element_type
{
	_vertex_element_type_float1 = 0,
	_vertex_element_type_float2,
	_vertex_element_type_float3,
	_vertex_element_type_float4,
	_vertex_element_type_byte1,
	_vertex_element_type_byte2,
	_vertex_element_type_byte3,
	_vertex_element_type_byte4,
	_vertex_element_type_short1,
	_vertex_element_type_short2,
	_vertex_element_type_short3,
	_vertex_element_type_short4,
	_vertex_element_type_normalized_short1,
	_vertex_element_type_normalized_short2,
	_vertex_element_type_normalized_short3,
	_vertex_element_type_normalized_short4,
	_vertex_element_type_normalized_packed3,
	_vertex_element_type_color,

	k_number_of_vertex_element_types
};

enum e_rasterizer_vertex_attribute
{
	_rasterizer_vertex_attribute_terminator = -1,
	_rasterizer_vertex_attribute_skip_bytes = -2,

	_rasterizer_vertex_attribute_position = 0,
	_rasterizer_vertex_attribute_node_indices,
	_rasterizer_vertex_attribute_node_weights,
	_rasterizer_vertex_attribute_texcoord,
	_rasterizer_vertex_attribute_normal,
	_rasterizer_vertex_attribute_binormal,
	_rasterizer_vertex_attribute_tangent,
	_rasterizer_vertex_attribute_anisotropic_binormal,
	_rasterizer_vertex_attribute_secondary_texcoord,
	_rasterizer_vertex_attribute_secondary_position,
	_rasterizer_vertex_attribute_secondary_node_indices,
	_rasterizer_vertex_attribute_secondary_node_weights,
	_rasterizer_vertex_attribute_secondary_isq_select,
	_rasterizer_vertex_attribute_color,
	_rasterizer_vertex_attribute_tint_factor,
	_rasterizer_vertex_attribute_dsq_plane,

	NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES
};

/* the vertex data registers, with the numbers of the attributes */
enum
{
	_rasterizer_vertex_register_texcoord = _rasterizer_vertex_attribute_texcoord
};

enum e_rasterizer_vertex_declaration
{
	_rasterizer_vertex_declaration_none = 0,
	_rasterizer_vertex_declaration_rigid,
	_rasterizer_vertex_declaration_rigid_compressed,
	_rasterizer_vertex_declaration_skinned_1_node,
	_rasterizer_vertex_declaration_skinned_1_node_compressed,
	_rasterizer_vertex_declaration_skinned_2_nodes,
	_rasterizer_vertex_declaration_skinned_2_nodes_compressed,
	_rasterizer_vertex_declaration_skinned_3_nodes,
	_rasterizer_vertex_declaration_skinned_3_nodes_compressed,
	_rasterizer_vertex_declaration_skinned_4_nodes,
	_rasterizer_vertex_declaration_skinned_4_nodes_compressed,
	_rasterizer_vertex_declaration_skinning_1_node,
	_rasterizer_vertex_declaration_skinning_2_nodes,
	_rasterizer_vertex_declaration_skinning_3_nodes,
	_rasterizer_vertex_declaration_skinning_4_nodes,
	_rasterizer_vertex_declaration_secondary_rigid,
	_rasterizer_vertex_declaration_secondary_rigid_compressed,
	_rasterizer_vertex_declaration_secondary_skinned_1_node,
	_rasterizer_vertex_declaration_secondary_skinned_1_node_compressed,
	_rasterizer_vertex_declaration_secondary_isq_select,
	_rasterizer_vertex_declaration_rigid_dsq_plane,
	_rasterizer_vertex_declaration_rigid_dsq_plane_compressed,
	_rasterizer_vertex_declaration_skinned_1_node_dsq_plane,
	_rasterizer_vertex_declaration_skinned_1_node_dsq_plane_compressed,
	_rasterizer_vertex_declaration_texcoord,
	_rasterizer_vertex_declaration_texcoord_compressed,
	_rasterizer_vertex_declaration_tangent_space,
	_rasterizer_vertex_declaration_tangent_space_compressed,
	_rasterizer_vertex_declaration_anisotropic_binormal,
	_rasterizer_vertex_declaration_anisotropic_binormal_compressed,
	_rasterizer_vertex_declaration_secondary_texcoord,
	_rasterizer_vertex_declaration_secondary_texcoord_compressed,
	_rasterizer_vertex_declaration_texcoord_normal,
	_rasterizer_vertex_declaration_texcoord_normal_compressed,
	_rasterizer_vertex_declaration_texcoord_tangent_space,
	_rasterizer_vertex_declaration_texcoord_tangent_space_compressed,
	_rasterizer_vertex_declaration_dynamic_screen,
	_rasterizer_vertex_declaration_dynamic_screen_transformed_4_texcoords,
	_rasterizer_vertex_declaration_dynamic_unlit_compressed,
	_rasterizer_vertex_declaration_dynamic_unlit_3d_texcoord,
	_rasterizer_vertex_declaration_particle,
	_rasterizer_vertex_declaration_particle_drawprim,
	_rasterizer_vertex_declaration_debug,
	_rasterizer_vertex_declaration_decal,
	_rasterizer_vertex_declaration_color,
	_rasterizer_vertex_declaration_incident_radiosity_compressed,

	NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS
};

enum e_rasterizer_vertex_type
{
	_rasterizer_vertex_type_none = 0,
	_rasterizer_vertex_type_rigid,
	_rasterizer_vertex_type_rigid_compressed,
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

	NUMBER_OF_RASTERIZER_VERTEX_TYPES
};

enum
{
	MAXIMUM_REGISTER_MAPPINGS_PER_VERTEX_DECLARATION = 10
};

/* ---------- forward declarations */

struct geometry_vertex;

/* ---------- types */

/* The format is an e_vertex_element_type, or the number of bytes that a _rasterizer_vertex_attribute_skip_bytes skips. */
struct rasterizer_vertex_register_mapping
{
	char attribute;
	char format;
};

struct rasterizer_vertex_declaration
{
	byte declaration_index;
	rasterizer_vertex_register_mapping register_mappings[MAXIMUM_REGISTER_MAPPINGS_PER_VERTEX_DECLARATION];
};

class c_vertex_fragment_real_vector3d
{
public:
	void set(real *src)
	{
		match_assert("..\\..\\source\\rasterizer\\rasterizer_vertex_definitions.h", 270, src);

		m_values[0] = src[0];
		m_values[1] = src[1];
		m_values[2] = src[2];
	}

private:
	real m_values[3];
};

class c_vertex_fragment_color
{
public:
	void get(unsigned long *dest) const
	{
		match_assert("..\\..\\source\\rasterizer\\rasterizer_vertex_definitions.h", 307, dest);

		dest[0] = m_values[0];
	}

	void set(unsigned long *src)
	{
		match_assert("..\\..\\source\\rasterizer\\rasterizer_vertex_definitions.h", 312, src);

		m_values[0] = src[0];
	}

private:
	unsigned long m_values[1];
};

#ifdef _XBOX

class c_vertex_fragment_normshort2
{
public:
	void set(short *src)
	{
		match_assert("..\\..\\source\\rasterizer\\rasterizer_vertex_definitions.h", 336, src);

		m_values[0] = src[0];
		m_values[1] = src[1];
	}

private:
	short m_values[2];
};

#else // _XBOX

real uncompress_int16_to_real(short i);

/* The vertex shaders of the PC have no normalized shorts, so the values are stored as reals. */
class c_vertex_fragment_normshort2
{
public:
	void set(short *src)
	{
		match_assert("..\\..\\source\\rasterizer\\rasterizer_vertex_definitions.h", 366, src);

		m_values[0] = uncompress_int16_to_real(src[0]);
		m_values[1] = uncompress_int16_to_real(src[1]);
	}

private:
	real m_values[2];
};

#endif // _XBOX

/* ---------- prototypes */

long rasterizer_vertex_get_stride_from_declaration(rasterizer_vertex_declaration const *declaration);
long rasterizer_vertex_get_stride_from_format(long vertex_format);
long rasterizer_vertex_get_register_from_attribute(long attribute);
rasterizer_vertex_declaration const *rasterizer_vertex_get_declaration(long vertex_declaration_index);
real uncompress_int8_to_real(byte i);
real uncompress_int16_to_real(short i);
void uncompress_int32_to_real_vector3d(unsigned long i, real_vector3d *result);
void rasterizer_vertex_write_skip_bytes(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write_position(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write_node_indices(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write_node_weights(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write_texcoord(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write_normal(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write_binormal(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write_tangent(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write_anisotropic_binormal(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write_secondary_texcoord(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data);
void rasterizer_vertex_write(rasterizer_vertex_declaration const *declaration, geometry_vertex const *vertex, void const **data);
bool rasterizer_vertex_type_is_always_compressed(long type);
long rasterizer_vertex_get_declaration_from_buffer_index(long vertex_buffer_index, long geometry_classification, unsigned long compression_flags, long max_nodes_per_vertex, bool transparent);
long rasterizer_vertex_get_declaration_from_auxiliary_buffer_index(long vertex_buffer_index, long geometry_classification, long geometry_subclassification, unsigned long compression_flags, bool transparent);
long rasterizer_vertex_get_type_from_declaration_index(long declaration_index);
byte compress_real_to_int8(real z);
byte compress_real_to_int8_clamp(real z);
short compress_real_to_int16(real z);
short compress_real_to_int16_clamp(real z);
unsigned long compress_real_vector3d_to_int32(real_vector3d const *v);
unsigned long compress_real_vector3d_to_int32_clamp(real_vector3d const *v);

#endif // __RASTERIZER_VERTEX_DEFINITIONS_H__
