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
	_rasterizer_vertex_attribute_incident_radiosity,
	_rasterizer_vertex_attribute_secondary_texcoord,
	_rasterizer_vertex_attribute_secondary_position,
	_rasterizer_vertex_attribute_secondary_node_indices,
	_rasterizer_vertex_attribute_secondary_node_weights,
	_rasterizer_vertex_attribute_secondary_isq_select,
	_rasterizer_vertex_attribute_color,
	_rasterizer_vertex_attribute_tint_factor,
	_rasterizer_vertex_attribute_dsq_plane,
	_rasterizer_vertex_attribute_billboard_offset,
	_rasterizer_vertex_attribute_billboard_axis,
	_rasterizer_vertex_attribute_pca_cluster_id,
	_rasterizer_vertex_attribute_pca_weights,

	NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES
};

enum e_rasterizer_vertex_declaration
{
	_rasterizer_vertex_declaration_none = 0,
	_rasterizer_vertex_declaration_rigid,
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
	_rasterizer_vertex_declaration_dynamic_screen_transformed,
	_rasterizer_vertex_declaration_dynamic_screen_transformed_4_texcoords,
	_rasterizer_vertex_declaration_dynamic_unlit_compressed,
	_rasterizer_vertex_declaration_dynamic_unlit,
	_rasterizer_vertex_declaration_dynamic_unlit_3d_texcoord,
	_rasterizer_vertex_declaration_particle,
	_rasterizer_vertex_declaration_particle_drawprim,
	_rasterizer_vertex_declaration_debug,
	_rasterizer_vertex_declaration_decal,
	_rasterizer_vertex_declaration_color,
	_rasterizer_vertex_declaration_color_compressed,
	_rasterizer_vertex_declaration_incident_radiosity_compressed,
	_rasterizer_vertex_declaration_dynamic_screen_transformed_tint_factor,
	_rasterizer_vertex_declaration_decorator_model,
	_rasterizer_vertex_declaration_decorator_model_compressed,
	_rasterizer_vertex_declaration_decorator_decal,
	_rasterizer_vertex_declaration_decorator_decal_compressed,
	_rasterizer_vertex_declaration_billboard,
	_rasterizer_vertex_declaration_billboard_compressed,
	_rasterizer_vertex_declaration_pca_weights,
	_rasterizer_vertex_declaration_pca_weights_compressed,
	_rasterizer_vertex_declaration_unknown58,
	_rasterizer_vertex_declaration_cloth,
	_rasterizer_vertex_declaration_particle_model,
	_rasterizer_vertex_declaration_particle_model_compressed,
	_rasterizer_vertex_declaration_dynamic_screen_transformed_no_color,
	_rasterizer_vertex_declaration_dynamic_screen_transformed_5_texcoords,
	_rasterizer_vertex_declaration_dynamic_screen_2_texcoords,
	_rasterizer_vertex_declaration_interpolators_0,
	_rasterizer_vertex_declaration_interpolators_1,
	_rasterizer_vertex_declaration_interpolators_2,
	_rasterizer_vertex_declaration_interpolators_3,
	_rasterizer_vertex_declaration_interpolators_4,
	_rasterizer_vertex_declaration_interpolators_5,
	_rasterizer_vertex_declaration_interpolators_6,
	_rasterizer_vertex_declaration_interpolators_7,

	NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS,

	/* gone in 2007, for code that is not converted yet */
	_rasterizer_vertex_declaration_rigid_compressed
};

enum
{
	MAXIMUM_REGISTER_MAPPINGS_PER_VERTEX_DECLARATION = 10
};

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

class c_vertex_fragment_real_vector2d
{
public:
	void set(real *src)
	{
		match_assert("e:\\h2v\\main\\source\\rasterizer\\rasterizer_vertex_definitions.h", 326, src);

		m_values[0] = src[0];
		m_values[1] = src[1];
	}

private:
	real m_values[2];
};

class c_vertex_fragment_real_vector3d
{
public:
	void set(real *src)
	{
		match_assert("e:\\h2v\\main\\source\\rasterizer\\rasterizer_vertex_definitions.h", 346, src);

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
		match_assert("e:\\h2v\\main\\source\\rasterizer\\rasterizer_vertex_definitions.h", 383, dest);

		dest[0] = m_values[0];
	}

	void set(unsigned long *src)
	{
		match_assert("e:\\h2v\\main\\source\\rasterizer\\rasterizer_vertex_definitions.h", 388, src);

		m_values[0] = src[0];
	}

private:
	unsigned long m_values[1];
};

#ifdef TAG_BUILD
struct rasterizer_vertex_decorator_decal
{
	real_point3d position;
	real_point2d texcoord0;
	real_point2d texcoord1;
	unsigned long color;
};

struct rasterizer_vertex_decorator_sprite
{
	real_point3d position;
	real_vector3d offset;
	real_vector3d axis;
	real_point2d texcoord;
	unsigned long color;
};
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
struct geometry_vertex;
#endif

byte rasterizer_vertex_get_stride_from_declaration(rasterizer_vertex_declaration const *declaration);
byte rasterizer_vertex_get_stride_from_format(long vertex_format);
long rasterizer_vertex_get_register_from_attribute(long attribute);
rasterizer_vertex_declaration const *rasterizer_vertex_get_declaration(long vertex_declaration_index);
#ifdef TAG_BUILD
void rasterizer_vertex_write_skip_bytes(rasterizer_vertex_register_mapping const *register_mapping, void **data);
void rasterizer_vertex_write_real_point3d(rasterizer_vertex_register_mapping const *register_mapping, real_point3d const *point, void **data);
void rasterizer_vertex_write_real_point2d(rasterizer_vertex_register_mapping const *register_mapping, real_point2d const *point, void **data);
void rasterizer_vertex_write_real_vector3d(rasterizer_vertex_register_mapping const *register_mapping, real_vector3d const *vector, void **data);
void rasterizer_vertex_write_color(rasterizer_vertex_register_mapping const *register_mapping, unsigned long color, void **data);
void rasterizer_vertex_write_node_indices(rasterizer_vertex_register_mapping const *register_mapping, long const *node_indices, void **data);
void rasterizer_vertex_write_node_weights(rasterizer_vertex_register_mapping const *register_mapping, real const *node_weights, void **data);
void rasterizer_vertex_write(rasterizer_vertex_declaration const *declaration, geometry_vertex const *vertex, void **data);
#endif
real uncompress_int8_to_real(byte i);
real uncompress_int16_to_real(short i);
void uncompress_int32_to_real_vector3d(unsigned long i, real_vector3d *result);
unsigned long rasterizer_vertex_get_attributes(byte declaration_index);

/* ---------- inline code */

/* What an attribute is for Direct3D 9: a D3DDECLUSAGE and its index. The names are made up. */
struct rasterizer_vertex_attribute_usage
{
	long usage;
	long usage_index;
};

extern rasterizer_vertex_attribute_usage rasterizer_vertex_attribute_usages[NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES];

inline long rasterizer_vertex_attribute_get_usage(unsigned long attribute)
{
	match_assert("e:\\h2v\\main\\source\\rasterizer\\rasterizer_vertex_definitions.h", 275, attribute < NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES);

	return rasterizer_vertex_attribute_usages[attribute].usage;
}

inline long rasterizer_vertex_attribute_get_usage_index(unsigned long attribute)
{
	match_assert("e:\\h2v\\main\\source\\rasterizer\\rasterizer_vertex_definitions.h", 281, attribute < NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES);

	return rasterizer_vertex_attribute_usages[attribute].usage_index;
}

#endif // __RASTERIZER_VERTEX_DEFINITIONS_H__
