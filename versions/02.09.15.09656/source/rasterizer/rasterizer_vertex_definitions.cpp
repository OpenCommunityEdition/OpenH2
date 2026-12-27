/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_definitions.h"

/* ---------- constants */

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
	_geometry_subclassification_opaque_default = 0,
	_geometry_subclassification_opaque_faceted,
	_geometry_subclassification_transparent_default,
	_geometry_subclassification_transparent_normal,
	_geometry_subclassification_transparent_tangent_space,

	NUMBER_OF_GEOMETRY_SUBCLASSIFICATIONS
};

enum
{
	_geometry_vertex_buffer_index_position = 0,
	_geometry_vertex_buffer_index_texcoord,
	_geometry_vertex_buffer_index_tangent_space,

	NUMBER_OF_GEOMETRY_VERTEX_BUFFERS
};

enum
{
	_geometry_auxiliary_vertex_buffer_index_anisotropic_binormal = 0,
	_geometry_auxiliary_vertex_buffer_index_secondary_texcoord,

	NUMBER_OF_GEOMETRY_AUXILIARY_VERTEX_BUFFERS,

	_geometry_auxiliary_vertex_buffer_index_transparent_texcoord = 0
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\rasterizer\\rasterizer_vertex_definitions.cpp"

/* ---------- types */

struct geometry_point
{
	real_point3d position;
	long node_indices_OLD[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	long node_indices_NEW[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	long use_new_node_indices;
	long adjusted_compound_node_index;
};

struct geometry_vertex
{
	geometry_point point;
	real_point2d texcoord;
	real_vector3d normal;
	real_vector3d binormal;
	real_vector3d tangent;
	real_vector3d anisotropic_binormal;
	real_point2d secondary_texcoord;
	byte unknown84[64];
};

/* ---------- prototypes */

void rasterizer_vertex_write_skip_bytes(rasterizer_vertex_register_mapping const *register_mapping, void **data);
void rasterizer_vertex_write_real_point3d(rasterizer_vertex_register_mapping const *register_mapping, real_point3d const *point, void **data);
void rasterizer_vertex_write_real_point2d(rasterizer_vertex_register_mapping const *register_mapping, real_point2d const *point, void **data);
void rasterizer_vertex_write_real_vector3d(rasterizer_vertex_register_mapping const *register_mapping, real_vector3d const *vector, void **data);
void rasterizer_vertex_write_color(rasterizer_vertex_register_mapping const *register_mapping, unsigned long color, void **data);
void rasterizer_vertex_write_node_indices(rasterizer_vertex_register_mapping const *register_mapping, long const *node_indices, void **data);
void rasterizer_vertex_write_node_weights(rasterizer_vertex_register_mapping const *register_mapping, real const *node_weights, void **data);
void rasterizer_vertex_write(rasterizer_vertex_declaration const *declaration, geometry_vertex const *vertex, void **data);
bool rasterizer_vertex_type_is_always_compressed(long type);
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

/* ---------- globals */

static rasterizer_vertex_declaration const rasterizer_vertex_declaration_table[NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS]=
{
	{
		_rasterizer_vertex_declaration_none,
		{
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_rigid,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_rigid_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_normalized_short3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_1_node,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte1 },
			{ _rasterizer_vertex_attribute_skip_bytes, 3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_1_node_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_normalized_short3 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte1 },
			{ _rasterizer_vertex_attribute_skip_bytes, 1 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_2_nodes,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte2 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_2_nodes_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_normalized_short3 },
			{ _rasterizer_vertex_attribute_skip_bytes, 2 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte2 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_3_nodes,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte3 },
			{ _rasterizer_vertex_attribute_skip_bytes, 1 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte3 },
			{ _rasterizer_vertex_attribute_skip_bytes, 1 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_3_nodes_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_normalized_short3 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte3 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_4_nodes,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte4 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_4_nodes_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_normalized_short3 },
			{ _rasterizer_vertex_attribute_skip_bytes, 2 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte4 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinning_1_node,
		{
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte1 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinning_2_nodes,
		{
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte2 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinning_3_nodes,
		{
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte3 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinning_4_nodes,
		{
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte4 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_secondary_rigid,
		{
			{ _rasterizer_vertex_attribute_secondary_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_secondary_rigid_compressed,
		{
			{ _rasterizer_vertex_attribute_secondary_position, _vertex_element_type_normalized_short3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_secondary_skinned_1_node,
		{
			{ _rasterizer_vertex_attribute_secondary_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_secondary_node_indices, _vertex_element_type_byte1 },
			{ _rasterizer_vertex_attribute_skip_bytes, 3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_secondary_skinned_1_node_compressed,
		{
			{ _rasterizer_vertex_attribute_secondary_position, _vertex_element_type_normalized_short3 },
			{ _rasterizer_vertex_attribute_secondary_node_indices, _vertex_element_type_byte1 },
			{ _rasterizer_vertex_attribute_skip_bytes, 1 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_secondary_isq_select,
		{
			{ _rasterizer_vertex_attribute_secondary_isq_select, _vertex_element_type_byte1 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_rigid_dsq_plane,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_skip_bytes, 4 },
			{ _rasterizer_vertex_attribute_dsq_plane, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_rigid_dsq_plane_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_normalized_short3 },
			{ _rasterizer_vertex_attribute_skip_bytes, 2 },
			{ _rasterizer_vertex_attribute_dsq_plane, _vertex_element_type_normalized_short4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_1_node_dsq_plane,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte1 },
			{ _rasterizer_vertex_attribute_skip_bytes, 3 },
			{ _rasterizer_vertex_attribute_dsq_plane, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_skinned_1_node_dsq_plane_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_normalized_short3 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_byte1 },
			{ _rasterizer_vertex_attribute_skip_bytes, 1 },
			{ _rasterizer_vertex_attribute_dsq_plane, _vertex_element_type_normalized_short4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_texcoord,
		{
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_texcoord_compressed,
		{
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_normalized_short2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_tangent_space,
		{
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_tangent_space_compressed,
		{
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_anisotropic_binormal,
		{
			{ _rasterizer_vertex_attribute_anisotropic_binormal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_anisotropic_binormal_compressed,
		{
			{ _rasterizer_vertex_attribute_anisotropic_binormal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_secondary_texcoord,
		{
			{ _rasterizer_vertex_attribute_secondary_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_secondary_texcoord_compressed,
		{
			{ _rasterizer_vertex_attribute_secondary_texcoord, _vertex_element_type_normalized_short2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_texcoord_normal,
		{
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_texcoord_normal_compressed,
		{
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_normalized_short2 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_texcoord_tangent_space,
		{
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_texcoord_tangent_space_compressed,
		{
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_normalized_short2 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_dynamic_screen,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_dynamic_screen_transformed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_dynamic_screen_transformed_4_texcoords,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_dynamic_unlit_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_normalized_short2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_dynamic_unlit,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_dynamic_unlit_3d_texcoord,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_particle,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_float1 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_anisotropic_binormal, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_secondary_texcoord, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_particle_drawprim,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_short4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_debug,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_decal,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_color,
		{
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_color_compressed,
		{
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_byte3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_incident_radiosity_compressed,
		{
			{ _rasterizer_vertex_attribute_incident_radiosity, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_dynamic_screen_transformed_tint_factor,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_tint_factor, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_decorator_model,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_decorator_model_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_decorator_decal,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_secondary_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_decorator_decal_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_normalized_short2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_billboard,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_billboard_offset, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_billboard_axis, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_billboard_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_billboard_offset, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_billboard_axis, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_normalized_short2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_pca_weights,
		{
			{ _rasterizer_vertex_attribute_pca_cluster_id, _vertex_element_type_float1 },
			{ _rasterizer_vertex_attribute_pca_weights, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_pca_weights_compressed,
		{
			{ _rasterizer_vertex_attribute_pca_cluster_id, _vertex_element_type_short1 },
			{ _rasterizer_vertex_attribute_pca_weights, _vertex_element_type_normalized_short4 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_unknown58,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_node_indices, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_cloth,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_particle_model,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_particle_model_compressed,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_normal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_dynamic_screen_transformed_no_color,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_float4 },
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
};

/* ---------- public code */

void rasterizer_vertex_write_skip_bytes(
	rasterizer_vertex_register_mapping const *register_mapping,
	void **data)
{
	match_assert(THIS_FILE, 30, register_mapping);
	match_assert(THIS_FILE, 31, data && *data);
}

void rasterizer_vertex_write_real_point3d(
	rasterizer_vertex_register_mapping const *register_mapping,
	real_point3d const *point,
	void **data)
{
	match_assert(THIS_FILE, 42, register_mapping);
	match_assert(THIS_FILE, 43, point);
	match_assert(THIS_FILE, 44, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float3:
		*(real_point3d *)*data= *point;
		*data= (real_point3d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short3:
		match_vassert(THIS_FILE, 52, false, "###bernief $TODO");
		*(short *)*data= compress_real_to_int16_clamp(point->x);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(point->y);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(point->z);
		*data= (short *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 58);
	}
}

void rasterizer_vertex_write_real_point2d(
	rasterizer_vertex_register_mapping const *register_mapping,
	real_point2d const *point,
	void **data)
{
	match_assert(THIS_FILE, 69, register_mapping);
	match_assert(THIS_FILE, 70, point);
	match_assert(THIS_FILE, 71, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float2:
		*(real_point2d *)*data= *point;
		*data= (real_point2d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short2:
		*(short *)*data= compress_real_to_int16_clamp(point->x);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(point->y);
		*data= (short *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 84);
	}
}

void rasterizer_vertex_write_real_vector3d(
	rasterizer_vertex_register_mapping const *register_mapping,
	real_vector3d const *vector,
	void **data)
{
	match_assert(THIS_FILE, 95, register_mapping);
	match_assert(THIS_FILE, 96, vector);
	match_assert(THIS_FILE, 97, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float3:
		*(real_vector3d *)*data= *vector;
		*data= (real_vector3d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short3:
		*(short *)*data= compress_real_to_int16_clamp(vector->i);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vector->j);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vector->k);
		*data= (short *)*data + 1;
		break;
	case _vertex_element_type_normalized_packed3:
		*(unsigned long *)*data= compress_real_vector3d_to_int32_clamp(vector);
		*data= (unsigned long *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 113);
	}
}

void rasterizer_vertex_write_color(
	rasterizer_vertex_register_mapping const *register_mapping,
	unsigned long color,
	void **data)
{
	match_assert(THIS_FILE, 124, register_mapping);
	match_assert(THIS_FILE, 125, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_color:
		*(unsigned long *)*data= color;
		*data= (unsigned long *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 133);
	}
}

void rasterizer_vertex_write_node_indices(
	rasterizer_vertex_register_mapping const *register_mapping,
	long const *node_indices,
	void **data)
{
	match_assert(THIS_FILE, 144, register_mapping);
	match_assert(THIS_FILE, 145, node_indices);
	match_assert(THIS_FILE, 146, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_byte1:
		*(byte *)*data= (byte)node_indices[0];
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte2:
		*(byte *)*data= (byte)node_indices[0];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[1];
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte3:
		*(byte *)*data= (byte)node_indices[0];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[1];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[2];
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte4:
		*(byte *)*data= (byte)node_indices[0];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[1];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[2];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[3];
		*data= (byte *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 169);
	}
}

void rasterizer_vertex_write_node_weights(
	rasterizer_vertex_register_mapping const *register_mapping,
	real const *node_weights,
	void **data)
{
	match_assert(THIS_FILE, 180, register_mapping);
	match_assert(THIS_FILE, 181, node_weights);
	match_assert(THIS_FILE, 182, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_byte2:
		*(byte *)*data= compress_real_to_int8_clamp(node_weights[0]);
		*data= (byte *)*data + 1;
		*(byte *)*data= UNSIGNED_CHAR_MAX;
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte3:
		*(byte *)*data= compress_real_to_int8_clamp(node_weights[0]);
		*data= (byte *)*data + 1;
		*(byte *)*data= compress_real_to_int8_clamp(node_weights[1]);
		*data= (byte *)*data + 1;
		*(byte *)*data= UNSIGNED_CHAR_MAX;
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte4:
		*(byte *)*data= compress_real_to_int8_clamp(node_weights[0]);
		*data= (byte *)*data + 1;
		*(byte *)*data= compress_real_to_int8_clamp(node_weights[1]);
		*data= (byte *)*data + 1;
		*(byte *)*data= compress_real_to_int8_clamp(node_weights[2]);
		*data= (byte *)*data + 1;
		*(byte *)*data= UNSIGNED_CHAR_MAX;
		*data= (byte *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 202);
	}
}

void rasterizer_vertex_write(
	rasterizer_vertex_declaration const *declaration,
	geometry_vertex const *vertex,
	void **data)
{
	match_assert(THIS_FILE, 217, declaration);
	match_assert(THIS_FILE, 218, vertex);
	match_assert(THIS_FILE, 219, data && *data);

	for (long register_mapping_index= 0; register_mapping_index<NUMBEROF(declaration->register_mappings); register_mapping_index++)
	{
		rasterizer_vertex_register_mapping const *register_mapping= &declaration->register_mappings[register_mapping_index];

		if (register_mapping->attribute>=0)
		{
			switch (register_mapping->attribute)
			{
			case _rasterizer_vertex_attribute_position:
				rasterizer_vertex_write_real_point3d(register_mapping, &vertex->point.position, data);
				break;
			case _rasterizer_vertex_attribute_node_indices:
				rasterizer_vertex_write_node_indices(register_mapping, vertex->point.node_indices_NEW, data);
				break;
			case _rasterizer_vertex_attribute_node_weights:
				rasterizer_vertex_write_node_weights(register_mapping, vertex->point.node_weights, data);
				break;
			case _rasterizer_vertex_attribute_texcoord:
				rasterizer_vertex_write_real_point2d(register_mapping, &vertex->texcoord, data);
				break;
			case _rasterizer_vertex_attribute_normal:
				rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->normal, data);
				break;
			case _rasterizer_vertex_attribute_binormal:
				rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->binormal, data);
				break;
			case _rasterizer_vertex_attribute_tangent:
				rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->tangent, data);
				break;
			case _rasterizer_vertex_attribute_anisotropic_binormal:
				rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->anisotropic_binormal, data);
				break;
			case _rasterizer_vertex_attribute_incident_radiosity:
				rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->anisotropic_binormal, data);
				break;
			case _rasterizer_vertex_attribute_secondary_texcoord:
				rasterizer_vertex_write_real_point2d(register_mapping, &vertex->secondary_texcoord, data);
				break;
			default:
				match_unreachable(THIS_FILE, 261);
			}
		}
		else if (register_mapping->attribute==_rasterizer_vertex_attribute_skip_bytes)
		{
			match_assert(THIS_FILE, 266, register_mapping->format>0);

			/* this clears and advances the pointer to the data, not the data */
			csmemset(data, 0, register_mapping->format);
			data= (void **)((byte *)data + register_mapping->format);
		}
		else if (register_mapping->attribute==_rasterizer_vertex_attribute_terminator)
		{
			break;
		}
	}
}

byte rasterizer_vertex_get_stride_from_declaration(
	rasterizer_vertex_declaration const *declaration)
{
	long stride= 0;
	long register_mapping_index;

	match_assert(THIS_FILE, 850, declaration);

	for (register_mapping_index= 0; register_mapping_index<NUMBEROF(declaration->register_mappings); register_mapping_index++)
	{
		rasterizer_vertex_register_mapping const *register_mapping= &declaration->register_mappings[register_mapping_index];

		if (register_mapping->attribute>=0)
		{
			match_assert(THIS_FILE, 858, register_mapping->attribute<NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES);
			stride+= rasterizer_vertex_get_stride_from_format(register_mapping->format);
		}
		else if (register_mapping->attribute==_rasterizer_vertex_attribute_skip_bytes)
		{
			match_assert(THIS_FILE, 863, register_mapping->format>0);
			stride+= register_mapping->format;
		}
		else if (register_mapping->attribute==_rasterizer_vertex_attribute_terminator)
		{
			match_assert(THIS_FILE, 868, register_mapping_index>0);
			break;
		}
		else
		{
			match_unreachable(THIS_FILE, 873);
		}
	}

	match_assert(THIS_FILE, 877, stride<=UNSIGNED_CHAR_MAX);

	return (byte)stride;
}

byte rasterizer_vertex_get_stride_from_format(
	long vertex_format)
{
	long stride= 0;

	switch (vertex_format)
	{
	case _vertex_element_type_float1:
		stride= 4;
		break;
	case _vertex_element_type_float2:
		stride= 8;
		break;
	case _vertex_element_type_float3:
		stride= 12;
		break;
	case _vertex_element_type_float4:
		stride= 16;
		break;
	case _vertex_element_type_byte1:
		stride= 1;
		break;
	case _vertex_element_type_byte2:
		stride= 2;
		break;
	case _vertex_element_type_byte3:
		stride= 3;
		break;
	case _vertex_element_type_byte4:
		stride= 4;
		break;
	case _vertex_element_type_short1:
		stride= 2;
		break;
	case _vertex_element_type_short2:
		stride= 4;
		break;
	case _vertex_element_type_short3:
		stride= 6;
		break;
	case _vertex_element_type_short4:
		stride= 8;
		break;
	case _vertex_element_type_normalized_short1:
		stride= 2;
		break;
	case _vertex_element_type_normalized_short2:
		stride= 4;
		break;
	case _vertex_element_type_normalized_short3:
		stride= 6;
		break;
	case _vertex_element_type_normalized_short4:
		stride= 8;
		break;
	case _vertex_element_type_normalized_packed3:
		stride= 4;
		break;
	case _vertex_element_type_color:
		stride= 4;
		break;
	default:
		match_unreachable(THIS_FILE, 944);
	}

	match_assert(THIS_FILE, 947, stride<=UNSIGNED_CHAR_MAX);

	return (byte)stride;
}

long rasterizer_vertex_get_register_from_attribute(
	long attribute)
{
	long register_index= NONE;

	switch (attribute)
	{
	case _rasterizer_vertex_attribute_position:
		register_index= 0;
		break;
	case _rasterizer_vertex_attribute_node_indices:
		register_index= 1;
		break;
	case _rasterizer_vertex_attribute_node_weights:
		register_index= 2;
		break;
	case _rasterizer_vertex_attribute_texcoord:
		register_index= 3;
		break;
	case _rasterizer_vertex_attribute_normal:
		register_index= 4;
		break;
	case _rasterizer_vertex_attribute_binormal:
		register_index= 5;
		break;
	case _rasterizer_vertex_attribute_tangent:
		register_index= 6;
		break;
	case _rasterizer_vertex_attribute_anisotropic_binormal:
		register_index= 7;
		break;
	case _rasterizer_vertex_attribute_secondary_texcoord:
		register_index= 8;
		break;
	case _rasterizer_vertex_attribute_secondary_position:
		register_index= 3;
		break;
	case _rasterizer_vertex_attribute_secondary_node_indices:
		register_index= 4;
		break;
	case _rasterizer_vertex_attribute_secondary_node_weights:
		register_index= 5;
		break;
	case _rasterizer_vertex_attribute_secondary_isq_select:
		register_index= 6;
		break;
	case _rasterizer_vertex_attribute_dsq_plane:
		register_index= 3;
		break;
	case _rasterizer_vertex_attribute_color:
		register_index= 9;
		break;
	case _rasterizer_vertex_attribute_tint_factor:
		register_index= 8;
		break;
	default:
		match_unreachable(THIS_FILE, 1008);
	}

	return register_index;
}

bool rasterizer_vertex_type_is_always_compressed(
	long type)
{
	bool always_compressed= false;

	if (get_runtime_platform_type()==_runtime_platform_xbox)
	{
		switch (type)
		{
		case _rasterizer_vertex_type_tangent_space:
		case _rasterizer_vertex_type_anisotropic_binormal:
			always_compressed= true;
			break;
		default:
			always_compressed= false;
		}
	}

	return always_compressed;
}

rasterizer_vertex_declaration const *rasterizer_vertex_get_declaration(
	long vertex_declaration_index)
{
	match_assert(THIS_FILE, 1042, vertex_declaration_index>=0 && vertex_declaration_index<NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS);
	match_assert(THIS_FILE, 1043, vertex_declaration_index!=_rasterizer_vertex_declaration_none);

	return &rasterizer_vertex_declaration_table[vertex_declaration_index];
}

long rasterizer_vertex_get_declaration_from_buffer_index(
	long vertex_buffer_index,
	long geometry_classification,
	unsigned long compression_flags,
	long max_nodes_per_vertex,
	bool transparent)
{
	long vertex_declaration_index= NONE;
	bool use_pc_formats= get_runtime_platform_type()==_runtime_platform_not_xbox;

	match_assert(THIS_FILE, 1058, max_nodes_per_vertex<=geometry_classification_get_max_nodes_per_vertex(geometry_classification));

	switch (vertex_buffer_index)
	{
	case _geometry_vertex_buffer_index_position:
		if (TEST_FLAG(compression_flags, _geometry_compression_position_bit) && !use_pc_formats)
		{
			switch (geometry_classification)
			{
			case _geometry_classification_rigid:
				vertex_declaration_index= _rasterizer_vertex_declaration_rigid_compressed;
				break;
			case _geometry_classification_rigid_boned:
				vertex_declaration_index= _rasterizer_vertex_declaration_skinned_1_node_compressed;
				break;
			case _geometry_classification_skinned:
				switch (max_nodes_per_vertex)
				{
				case 1:
					vertex_declaration_index= _rasterizer_vertex_declaration_skinned_1_node_compressed;
					break;
				case 2:
					vertex_declaration_index= _rasterizer_vertex_declaration_skinned_2_nodes_compressed;
					break;
				case 3:
					vertex_declaration_index= _rasterizer_vertex_declaration_skinned_3_nodes_compressed;
					break;
				case 4:
					vertex_declaration_index= _rasterizer_vertex_declaration_skinned_4_nodes_compressed;
					break;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 1093);
			}
		}
		else
		{
			switch (geometry_classification)
			{
			case _geometry_classification_world:
			case _geometry_classification_rigid:
				vertex_declaration_index= _rasterizer_vertex_declaration_rigid;
				break;
			case _geometry_classification_rigid_boned:
				vertex_declaration_index= _rasterizer_vertex_declaration_skinned_1_node;
				break;
			case _geometry_classification_skinned:
				switch (max_nodes_per_vertex)
				{
				case 1:
					vertex_declaration_index= _rasterizer_vertex_declaration_skinned_1_node;
					break;
				case 2:
					vertex_declaration_index= _rasterizer_vertex_declaration_skinned_2_nodes;
					break;
				case 3:
					vertex_declaration_index= _rasterizer_vertex_declaration_skinned_3_nodes;
					break;
				case 4:
					vertex_declaration_index= _rasterizer_vertex_declaration_skinned_4_nodes;
					break;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 1125);
			}
		}
		break;
	case _geometry_vertex_buffer_index_texcoord:
		match_assert(THIS_FILE, 1130, !transparent);

		if (TEST_FLAG(compression_flags, _geometry_compression_texcoord_bit) && !use_pc_formats)
		{
			vertex_declaration_index= _rasterizer_vertex_declaration_texcoord_compressed;
		}
		else
		{
			vertex_declaration_index= _rasterizer_vertex_declaration_texcoord;
		}
		break;
	case _geometry_vertex_buffer_index_tangent_space:
		match_assert(THIS_FILE, 1141, !transparent);

		if (rasterizer_vertex_type_is_always_compressed(_rasterizer_vertex_type_tangent_space) && !use_pc_formats)
		{
			vertex_declaration_index= _rasterizer_vertex_declaration_tangent_space_compressed;
		}
		else
		{
			vertex_declaration_index= _rasterizer_vertex_declaration_tangent_space;
		}
		break;
	default:
		match_unreachable(THIS_FILE, 1152);
	}

	return vertex_declaration_index;
}

long rasterizer_vertex_get_declaration_from_auxiliary_buffer_index(
	long vertex_buffer_index,
	long geometry_classification,
	long geometry_subclassification,
	unsigned long compression_flags,
	bool transparent)
{
	long vertex_declaration_index= NONE;

	if (transparent)
	{
		match_assert(THIS_FILE, 1170, vertex_buffer_index==_geometry_auxiliary_vertex_buffer_index_transparent_texcoord);

		switch (geometry_subclassification)
		{
		case _geometry_subclassification_transparent_default:
			if (TEST_FLAG(compression_flags, _geometry_compression_texcoord_bit))
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_texcoord_compressed;
			}
			else
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_texcoord;
			}
			break;
		case _geometry_subclassification_transparent_normal:
			if (TEST_FLAG(compression_flags, _geometry_compression_texcoord_bit))
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_texcoord_normal_compressed;
			}
			else
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_texcoord_normal;
			}
			break;
		case _geometry_subclassification_transparent_tangent_space:
			if (TEST_FLAG(compression_flags, _geometry_compression_texcoord_bit))
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_texcoord_tangent_space_compressed;
			}
			else
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_texcoord_tangent_space;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 1205);
		}
	}
	else
	{
		match_assert(THIS_FILE, 1210, geometry_subclassification==_geometry_subclassification_opaque_default || geometry_subclassification==_geometry_subclassification_opaque_faceted);

		switch (vertex_buffer_index)
		{
		case _geometry_auxiliary_vertex_buffer_index_secondary_texcoord:
			if (TEST_FLAG(compression_flags, _geometry_compression_secondary_texcoord_bit))
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_secondary_texcoord_compressed;
			}
			else
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_secondary_texcoord;
			}
			break;
		case _geometry_auxiliary_vertex_buffer_index_anisotropic_binormal:
			if (rasterizer_vertex_type_is_always_compressed(_rasterizer_vertex_type_anisotropic_binormal))
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_anisotropic_binormal_compressed;
			}
			else
			{
				vertex_declaration_index= _rasterizer_vertex_declaration_anisotropic_binormal;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 1235);
		}
	}

	return vertex_declaration_index;
}

long rasterizer_vertex_get_type_from_declaration_index(
	long declaration_index)
{
	long type;

	switch (declaration_index)
	{
	case _rasterizer_vertex_declaration_rigid:
		type= _rasterizer_vertex_type_rigid;
		break;
	case _rasterizer_vertex_declaration_rigid_compressed:
		type= _rasterizer_vertex_type_rigid_compressed;
		break;
	case _rasterizer_vertex_declaration_skinned_1_node:
		type= _rasterizer_vertex_type_skinned_1_node;
		break;
	case _rasterizer_vertex_declaration_skinned_1_node_compressed:
		type= _rasterizer_vertex_type_skinned_1_node_compressed;
		break;
	case _rasterizer_vertex_declaration_skinned_2_nodes:
		type= _rasterizer_vertex_type_skinned_2_nodes;
		break;
	case _rasterizer_vertex_declaration_skinned_2_nodes_compressed:
		type= _rasterizer_vertex_type_skinned_2_nodes_compressed;
		break;
	case _rasterizer_vertex_declaration_skinned_3_nodes:
		type= _rasterizer_vertex_type_skinned_3_nodes;
		break;
	case _rasterizer_vertex_declaration_skinned_3_nodes_compressed:
		type= _rasterizer_vertex_type_skinned_3_nodes_compressed;
		break;
	case _rasterizer_vertex_declaration_skinned_4_nodes:
		type= _rasterizer_vertex_type_skinned_4_nodes;
		break;
	case _rasterizer_vertex_declaration_skinned_4_nodes_compressed:
		type= _rasterizer_vertex_type_skinned_4_nodes_compressed;
		break;
	case _rasterizer_vertex_declaration_skinning_1_node:
		type= _rasterizer_vertex_type_skinning_1_node;
		break;
	case _rasterizer_vertex_declaration_skinning_2_nodes:
		type= _rasterizer_vertex_type_skinning_2_nodes;
		break;
	case _rasterizer_vertex_declaration_skinning_3_nodes:
		type= _rasterizer_vertex_type_skinning_3_nodes;
		break;
	case _rasterizer_vertex_declaration_skinning_4_nodes:
		type= _rasterizer_vertex_type_skinning_4_nodes;
		break;
	case _rasterizer_vertex_declaration_secondary_rigid:
		type= _rasterizer_vertex_type_rigid;
		break;
	case _rasterizer_vertex_declaration_secondary_rigid_compressed:
		type= _rasterizer_vertex_type_rigid_compressed;
		break;
	case _rasterizer_vertex_declaration_secondary_skinned_1_node:
		type= _rasterizer_vertex_type_skinned_1_node;
		break;
	case _rasterizer_vertex_declaration_secondary_skinned_1_node_compressed:
		type= _rasterizer_vertex_type_skinned_1_node_compressed;
		break;
	case _rasterizer_vertex_declaration_secondary_isq_select:
		type= _rasterizer_vertex_type_secondary_isq_select;
		break;
	case _rasterizer_vertex_declaration_rigid_dsq_plane:
		type= _rasterizer_vertex_type_rigid_dsq_plane;
		break;
	case _rasterizer_vertex_declaration_rigid_dsq_plane_compressed:
		type= _rasterizer_vertex_type_rigid_dsq_plane_compressed;
		break;
	case _rasterizer_vertex_declaration_skinned_1_node_dsq_plane:
		type= _rasterizer_vertex_type_skinned_1_node_dsq_plane;
		break;
	case _rasterizer_vertex_declaration_skinned_1_node_dsq_plane_compressed:
		type= _rasterizer_vertex_type_skinned_1_node_dsq_plane_compressed;
		break;
	case _rasterizer_vertex_declaration_texcoord:
	case _rasterizer_vertex_declaration_secondary_texcoord:
		type= _rasterizer_vertex_type_texcoord;
		break;
	case _rasterizer_vertex_declaration_texcoord_compressed:
	case _rasterizer_vertex_declaration_secondary_texcoord_compressed:
		type= _rasterizer_vertex_type_texcoord_compressed;
		break;
	case _rasterizer_vertex_declaration_tangent_space:
		type= _rasterizer_vertex_type_tangent_space;
		break;
	case _rasterizer_vertex_declaration_tangent_space_compressed:
		type= _rasterizer_vertex_type_tangent_space_compressed;
		break;
	case _rasterizer_vertex_declaration_anisotropic_binormal:
		type= _rasterizer_vertex_type_anisotropic_binormal;
		break;
	case _rasterizer_vertex_declaration_anisotropic_binormal_compressed:
		type= _rasterizer_vertex_type_anisotropic_binormal_compressed;
		break;
	case _rasterizer_vertex_declaration_texcoord_normal:
		type= _rasterizer_vertex_type_texcoord_normal;
		break;
	case _rasterizer_vertex_declaration_texcoord_normal_compressed:
		type= _rasterizer_vertex_type_texcoord_normal_compressed;
		break;
	case _rasterizer_vertex_declaration_texcoord_tangent_space:
		type= _rasterizer_vertex_type_texcoord_tangent_space;
		break;
	case _rasterizer_vertex_declaration_texcoord_tangent_space_compressed:
		type= _rasterizer_vertex_type_texcoord_tangent_space_compressed;
		break;
	default:
		match_unreachable(THIS_FILE, 1352);
	}

	return type;
}

byte compress_real_to_int8(
	real z)
{
	match_assert(THIS_FILE, 1391, z>=0.0f && z<=1.0f);

	return (byte)real_to_long_round(z*255.0f);
}

byte compress_real_to_int8_clamp(
	real z)
{
	return (byte)real_to_long_round(PIN(z, 0.0f, 1.0f)*255.0f);
}

short compress_real_to_int16(
	real z)
{
	match_assert(THIS_FILE, 1404, z>=-1.0f && z<=1.0f);

	return (short)real_to_long_floor(z*32767.5f);
}

short compress_real_to_int16_clamp(
	real z)
{
	return (short)real_to_long_floor(PIN(z, -1.0f, 1.0f)*32767.5f);
}

unsigned long compress_real_vector3d_to_int32(
	real_vector3d const *v)
{
	long i;
	long j;
	long k;

	match_assert(THIS_FILE, 1418, v);
	match_vassert(THIS_FILE, 1427, v->i>=-1.0f && v->i<=1.0f && v->j>=-1.0f && v->j<=1.0f && v->k>=-1.0f && v->k<=1.0f,
		csnzprintf(temporary, sizeof(temporary), "invalid vector= [%f %f %f] 0x%x%x%x", v->i, v->j, v->k,
		*(unsigned long *)&v->i, *(unsigned long *)&v->j, *(unsigned long *)&v->k));

	i= real_to_long_floor(v->i*1023.5f)&0x7ff;
	j= real_to_long_floor(v->j*1023.5f)&0x7ff;
	k= real_to_long_floor(v->k*511.5f)&0x3ff;

	{
		real_vector3d v2;

		uncompress_int32_to_real_vector3d((k<<22) | (j<<11) | i, &v2);
		match_assert(THIS_FILE, 1443, fabs(v2.i - v->i)<0.01f);
		match_assert(THIS_FILE, 1444, fabs(v2.j - v->j)<0.01f);
		match_assert(THIS_FILE, 1445, fabs(v2.k - v->k)<0.01f);
	}

	return (k<<22) | (j<<11) | i;
}

unsigned long compress_real_vector3d_to_int32_clamp(
	real_vector3d const *v)
{
	long i;
	long j;
	long k;

	match_assert(THIS_FILE, 1455, v);

	i= real_to_long_floor(PIN(v->i, -1.0f, 1.0f)*1023.5f)&0x7ff;
	j= real_to_long_floor(PIN(v->j, -1.0f, 1.0f)*1023.5f)&0x7ff;
	k= real_to_long_floor(PIN(v->k, -1.0f, 1.0f)*511.5f)&0x3ff;

	{
		real_vector3d v2;

		uncompress_int32_to_real_vector3d((k<<22) | (j<<11) | i, &v2);
		match_assert(THIS_FILE, 1472, fabs(v2.i - v->i)<0.01f);
		match_assert(THIS_FILE, 1473, fabs(v2.j - v->j)<0.01f);
		match_assert(THIS_FILE, 1474, fabs(v2.k - v->k)<0.01f);
	}

	return (k<<22) | (j<<11) | i;
}

real uncompress_int8_to_real(
	byte i)
{
	return i/255.0f;
}

real uncompress_int16_to_real(
	short i)
{
	return (2.0f*i + 1.0f)/65535.0f;
}

void uncompress_int32_to_real_vector3d(
	unsigned long i,
	real_vector3d *result)
{
	match_assert(THIS_FILE, 1508, result);

	result->i= ((real)(long)((i&0x7ff)<<21)/1048576.0f + 1.0f)/2047.0f;
	i>>= 11;
	result->j= ((real)(long)((i&0x7ff)<<21)/1048576.0f + 1.0f)/2047.0f;
	i>>= 11;
	result->k= ((real)(long)(i<<22)/2097152.0f + 1.0f)/1023.0f;
}

unsigned long rasterizer_vertex_get_attributes(
	byte declaration_index)
{
	match_assert(THIS_FILE, 1519, declaration_index<NUMBEROF(rasterizer_vertex_declaration_table));
	match_assert(THIS_FILE, 1520, rasterizer_vertex_declaration_table[declaration_index].declaration_index==declaration_index);

	unsigned long result= 0;
	rasterizer_vertex_register_mapping const *register_mapping= rasterizer_vertex_declaration_table[declaration_index].register_mappings;

	while (register_mapping->attribute!=_rasterizer_vertex_attribute_terminator)
	{
		if (register_mapping->attribute>=0)
		{
			SET_FLAG(result, register_mapping->attribute, true);
		}
		register_mapping++;
	}

	return result;
}
