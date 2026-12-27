/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_definitions.h"

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_vertex_definitions.cpp"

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
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_float3 },
#ifdef _XBOX
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_normalized_short2 },
#else
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
#endif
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
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_binormal, _vertex_element_type_float3 },
			{ _rasterizer_vertex_attribute_tangent, _vertex_element_type_float1 },
			{ _rasterizer_vertex_attribute_anisotropic_binormal, _vertex_element_type_float1 },
			{ _rasterizer_vertex_attribute_secondary_texcoord, _vertex_element_type_float2 },
			{ _rasterizer_vertex_attribute_color, _vertex_element_type_color },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
	{
		_rasterizer_vertex_declaration_particle_drawprim,
		{
			{ _rasterizer_vertex_attribute_position, _vertex_element_type_byte4 },
			{ _rasterizer_vertex_attribute_node_weights, _vertex_element_type_byte4 },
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
			{ _rasterizer_vertex_attribute_texcoord, _vertex_element_type_normalized_short2 },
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
		_rasterizer_vertex_declaration_incident_radiosity_compressed,
		{
			{ _rasterizer_vertex_attribute_anisotropic_binormal, _vertex_element_type_normalized_packed3 },
			{ _rasterizer_vertex_attribute_terminator },
		}
	},
};

/* ---------- public code */

void rasterizer_vertex_write_skip_bytes(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 40, register_mapping);
	match_assert(THIS_FILE, 41, vertex);
	match_assert(THIS_FILE, 42, data && *data);
}

void rasterizer_vertex_write_position(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 53, register_mapping);
	match_assert(THIS_FILE, 54, vertex);
	match_assert(THIS_FILE, 55, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float3:
		*(real_point3d *)*data= vertex->position;
		*data= (real_point3d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short3:
		match_vassert(THIS_FILE, 63, false, "###bernief $TODO");
		*(short *)*data= compress_real_to_int16_clamp(vertex->position.x);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->position.y);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->position.z);
		*data= (short *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 69);
	}
}

void rasterizer_vertex_write_node_indices(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 80, register_mapping);
	match_assert(THIS_FILE, 81, vertex);
	match_assert(THIS_FILE, 82, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_byte1:
		*(byte *)*data= (byte)vertex->node_indices_NEW[0];
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte2:
		*(byte *)*data= (byte)vertex->node_indices_NEW[0];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)vertex->node_indices_NEW[1];
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte3:
		*(byte *)*data= (byte)vertex->node_indices_NEW[0];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)vertex->node_indices_NEW[1];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)vertex->node_indices_NEW[2];
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte4:
		*(byte *)*data= (byte)vertex->node_indices_NEW[0];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)vertex->node_indices_NEW[1];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)vertex->node_indices_NEW[2];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)vertex->node_indices_NEW[3];
		*data= (byte *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 105);
	}
}

void rasterizer_vertex_write_node_weights(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 116, register_mapping);
	match_assert(THIS_FILE, 117, vertex);
	match_assert(THIS_FILE, 118, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_byte2:
		*(byte *)*data= compress_real_to_int8_clamp(vertex->node_weights[0]);
		*data= (byte *)*data + 1;
		*(byte *)*data= UNSIGNED_CHAR_MAX;
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte3:
		*(byte *)*data= compress_real_to_int8_clamp(vertex->node_weights[0]);
		*data= (byte *)*data + 1;
		*(byte *)*data= compress_real_to_int8_clamp(vertex->node_weights[1]);
		*data= (byte *)*data + 1;
		*(byte *)*data= UNSIGNED_CHAR_MAX;
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte4:
		*(byte *)*data= compress_real_to_int8_clamp(vertex->node_weights[0]);
		*data= (byte *)*data + 1;
		*(byte *)*data= compress_real_to_int8_clamp(vertex->node_weights[1]);
		*data= (byte *)*data + 1;
		*(byte *)*data= compress_real_to_int8_clamp(vertex->node_weights[2]);
		*data= (byte *)*data + 1;
		*(byte *)*data= UNSIGNED_CHAR_MAX;
		*data= (byte *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 138);
	}
}

void rasterizer_vertex_write_texcoord(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 149, register_mapping);
	match_assert(THIS_FILE, 150, vertex);
	match_assert(THIS_FILE, 151, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float2:
		*(real_point2d *)*data= vertex->texcoord;
		*data= (real_point2d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short2:
		match_vassert(THIS_FILE, 159, false, "###bernief $TODO");
		*(short *)*data= compress_real_to_int16_clamp(vertex->texcoord.x);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->texcoord.y);
		*data= (short *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 164);
	}
}

void rasterizer_vertex_write_normal(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 175, register_mapping);
	match_assert(THIS_FILE, 176, vertex);
	match_assert(THIS_FILE, 177, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float3:
		*(real_vector3d *)*data= vertex->normal;
		*data= (real_vector3d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short3:
		*(short *)*data= compress_real_to_int16_clamp(vertex->normal.i);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->normal.j);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->normal.k);
		*data= (short *)*data + 1;
		break;
	case _vertex_element_type_normalized_packed3:
		*(unsigned long *)*data= compress_real_vector3d_to_int32_clamp(&vertex->normal);
		*data= (unsigned long *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 193);
	}
}

void rasterizer_vertex_write_binormal(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 204, register_mapping);
	match_assert(THIS_FILE, 205, vertex);
	match_assert(THIS_FILE, 206, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float3:
		*(real_vector3d *)*data= vertex->binormal;
		*data= (real_vector3d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short3:
		*(short *)*data= compress_real_to_int16_clamp(vertex->binormal.i);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->binormal.j);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->binormal.k);
		*data= (short *)*data + 1;
		break;
	case _vertex_element_type_normalized_packed3:
		*(unsigned long *)*data= compress_real_vector3d_to_int32_clamp(&vertex->binormal);
		*data= (unsigned long *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 222);
	}
}

void rasterizer_vertex_write_tangent(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 233, register_mapping);
	match_assert(THIS_FILE, 234, vertex);
	match_assert(THIS_FILE, 235, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float3:
		*(real_vector3d *)*data= vertex->tangent;
		*data= (real_vector3d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short3:
		*(short *)*data= compress_real_to_int16_clamp(vertex->tangent.i);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->tangent.j);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->tangent.k);
		*data= (short *)*data + 1;
		break;
	case _vertex_element_type_normalized_packed3:
		*(unsigned long *)*data= compress_real_vector3d_to_int32_clamp(&vertex->tangent);
		*data= (unsigned long *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 251);
	}
}

void rasterizer_vertex_write_anisotropic_binormal(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 262, register_mapping);
	match_assert(THIS_FILE, 263, vertex);
	match_assert(THIS_FILE, 264, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float3:
		*(real_vector3d *)*data= vertex->anisotropic_binormal;
		*data= (real_vector3d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short3:
		*(short *)*data= compress_real_to_int16_clamp(vertex->anisotropic_binormal.i);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->anisotropic_binormal.j);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->anisotropic_binormal.k);
		*data= (short *)*data + 1;
		break;
	case _vertex_element_type_normalized_packed3:
		*(unsigned long *)*data= compress_real_vector3d_to_int32_clamp(&vertex->anisotropic_binormal);
		*data= (unsigned long *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 280);
	}
}

void rasterizer_vertex_write_secondary_texcoord(rasterizer_vertex_register_mapping const *register_mapping, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 291, register_mapping);
	match_assert(THIS_FILE, 292, vertex);
	match_assert(THIS_FILE, 293, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float2:
		*(real_point2d *)*data= vertex->secondary_texcoord;
		*data= (real_point2d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short2:
		match_vassert(THIS_FILE, 301, false, "###bernief $TODO");
		*(short *)*data= compress_real_to_int16_clamp(vertex->secondary_texcoord.x);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(vertex->secondary_texcoord.y);
		*data= (short *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 306);
	}
}

void rasterizer_vertex_write(rasterizer_vertex_declaration const *declaration, geometry_vertex const *vertex, void const **data)
{
	match_assert(THIS_FILE, 321, declaration);
	match_assert(THIS_FILE, 322, vertex);
	match_assert(THIS_FILE, 323, data && *data);

	for (long register_mapping_index= 0; register_mapping_index<NUMBEROF(declaration->register_mappings); register_mapping_index++)
	{
		rasterizer_vertex_register_mapping const *register_mapping= &declaration->register_mappings[register_mapping_index];

		if (register_mapping->attribute>=0)
		{
			switch (register_mapping->attribute)
			{
			case _rasterizer_vertex_attribute_position:
				rasterizer_vertex_write_position(register_mapping, vertex, data);
				break;
			case _rasterizer_vertex_attribute_node_indices:
				rasterizer_vertex_write_node_indices(register_mapping, vertex, data);
				break;
			case _rasterizer_vertex_attribute_node_weights:
				rasterizer_vertex_write_node_weights(register_mapping, vertex, data);
				break;
			case _rasterizer_vertex_attribute_texcoord:
				rasterizer_vertex_write_texcoord(register_mapping, vertex, data);
				break;
			case _rasterizer_vertex_attribute_normal:
				rasterizer_vertex_write_normal(register_mapping, vertex, data);
				break;
			case _rasterizer_vertex_attribute_binormal:
				rasterizer_vertex_write_binormal(register_mapping, vertex, data);
				break;
			case _rasterizer_vertex_attribute_tangent:
				rasterizer_vertex_write_tangent(register_mapping, vertex, data);
				break;
			case _rasterizer_vertex_attribute_anisotropic_binormal:
				rasterizer_vertex_write_anisotropic_binormal(register_mapping, vertex, data);
				break;
			case _rasterizer_vertex_attribute_secondary_texcoord:
				rasterizer_vertex_write_secondary_texcoord(register_mapping, vertex, data);
				break;
			default:
				match_unreachable(THIS_FILE, 361);
			}
		}
		else if (register_mapping->attribute==_rasterizer_vertex_attribute_skip_bytes)
		{
			match_assert(THIS_FILE, 366, register_mapping->format>0);

			/* this clears and advances the pointer to the data, not the data */
			csmemset(data, 0, register_mapping->format);
			data= (void const **)((byte *)data + register_mapping->format);
		}
		else if (register_mapping->attribute==_rasterizer_vertex_attribute_terminator)
		{
			break;
		}
	}
}

long rasterizer_vertex_get_stride_from_declaration(rasterizer_vertex_declaration const *declaration)
{
	long stride= 0;
	long register_mapping_index;

	match_assert(THIS_FILE, 784, declaration);

	for (register_mapping_index= 0; register_mapping_index<NUMBEROF(declaration->register_mappings); register_mapping_index++)
	{
		rasterizer_vertex_register_mapping const *register_mapping= &declaration->register_mappings[register_mapping_index];

		if (register_mapping->attribute>=0)
		{
			match_assert(THIS_FILE, 792, register_mapping->attribute<NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES);
			stride+= rasterizer_vertex_get_stride_from_format(register_mapping->format);
		}
		else if (register_mapping->attribute==_rasterizer_vertex_attribute_skip_bytes)
		{
			match_assert(THIS_FILE, 797, register_mapping->format>0);
			stride+= register_mapping->format;
		}
		else if (register_mapping->attribute==_rasterizer_vertex_attribute_terminator)
		{
			match_assert(THIS_FILE, 802, register_mapping_index>0);
			break;
		}
		else
		{
			match_unreachable(THIS_FILE, 807);
		}
	}

	return stride;
}

long rasterizer_vertex_get_stride_from_format(long vertex_format)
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
		match_unreachable(THIS_FILE, 876);
	}

	return stride;
}

long rasterizer_vertex_get_register_from_attribute(long attribute)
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
		match_unreachable(THIS_FILE, 935);
	}

	return register_index;
}

bool rasterizer_vertex_type_is_always_compressed(long type)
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

rasterizer_vertex_declaration const *rasterizer_vertex_get_declaration(long vertex_declaration_index)
{
	match_assert(THIS_FILE, 969, vertex_declaration_index>=0 && vertex_declaration_index<NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS);
	match_assert(THIS_FILE, 970, vertex_declaration_index!=_rasterizer_vertex_declaration_none);

	return &rasterizer_vertex_declaration_table[vertex_declaration_index];
}

long rasterizer_vertex_get_declaration_from_buffer_index(long vertex_buffer_index, long geometry_classification, unsigned long compression_flags, long max_nodes_per_vertex, bool transparent)
{
	long vertex_declaration_index= NONE;

	match_assert(THIS_FILE, 984, max_nodes_per_vertex<=geometry_classification_get_max_nodes_per_vertex(geometry_classification));

	switch (vertex_buffer_index)
	{
	case _geometry_vertex_buffer_position:
		if (TEST_FLAG(compression_flags, _geometry_compression_position_bit))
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
					if (transparent)
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinned_1_node_compressed;
					}
					else
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinning_1_node;
					}
					break;
				case 2:
					if (transparent)
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinned_2_nodes_compressed;
					}
					else
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinning_2_nodes;
					}
					break;
				case 3:
					if (transparent)
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinned_3_nodes_compressed;
					}
					else
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinning_3_nodes;
					}
					break;
				case 4:
					if (transparent)
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinned_4_nodes_compressed;
					}
					else
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinning_4_nodes;
					}
					break;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 1051);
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
					if (transparent)
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinned_1_node;
					}
					else
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinning_1_node;
					}
					break;
				case 2:
					if (transparent)
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinned_2_nodes;
					}
					else
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinning_2_nodes;
					}
					break;
				case 3:
					if (transparent)
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinned_3_nodes;
					}
					else
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinning_3_nodes;
					}
					break;
				case 4:
					if (transparent)
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinned_4_nodes;
					}
					else
					{
						vertex_declaration_index= _rasterizer_vertex_declaration_skinning_4_nodes;
					}
					break;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 1115);
			}
		}
		break;
	case _geometry_vertex_buffer_texcoord:
		match_assert(THIS_FILE, 1120, !transparent);

		if (TEST_FLAG(compression_flags, _geometry_compression_texcoord_bit))
		{
			vertex_declaration_index= _rasterizer_vertex_declaration_texcoord_compressed;
		}
		else
		{
			vertex_declaration_index= _rasterizer_vertex_declaration_texcoord;
		}
		break;
	case _geometry_vertex_buffer_tangent_space:
		match_assert(THIS_FILE, 1131, !transparent);

		if (rasterizer_vertex_type_is_always_compressed(_rasterizer_vertex_type_tangent_space))
		{
			vertex_declaration_index= _rasterizer_vertex_declaration_tangent_space_compressed;
		}
		else
		{
			vertex_declaration_index= _rasterizer_vertex_declaration_tangent_space;
		}
		break;
	default:
		match_unreachable(THIS_FILE, 1142);
	}

	return vertex_declaration_index;
}

long rasterizer_vertex_get_declaration_from_auxiliary_buffer_index(long vertex_buffer_index, long geometry_classification, long geometry_subclassification, unsigned long compression_flags, bool transparent)
{
	long vertex_declaration_index= NONE;

	if (transparent)
	{
		match_assert(THIS_FILE, 1160, vertex_buffer_index==_geometry_auxiliary_vertex_buffer_index_transparent_texcoord);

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
			match_unreachable(THIS_FILE, 1195);
		}
	}
	else
	{
		match_assert(THIS_FILE, 1200, geometry_subclassification==_geometry_subclassification_opaque_default || geometry_subclassification==_geometry_subclassification_opaque_faceted);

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
			match_unreachable(THIS_FILE, 1225);
		}
	}

	return vertex_declaration_index;
}

long rasterizer_vertex_get_type_from_declaration_index(long declaration_index)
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
		match_unreachable(THIS_FILE, 1342);
	}

	return type;
}

byte compress_real_to_int8(real z)
{
	match_assert(THIS_FILE, 1381, z>=0.0f && z<=1.0f);

	return (byte)real_to_long_round(z*255.0f);
}

byte compress_real_to_int8_clamp(real z)
{
	return (byte)real_to_long_round(PIN(z, 0.0f, 1.0f)*255.0f);
}

short compress_real_to_int16(real z)
{
	match_assert(THIS_FILE, 1394, z>=-1.0f && z<=1.0f);

	return (short)real_to_long_floor(z*32767.5f);
}

short compress_real_to_int16_clamp(real z)
{
	return (short)real_to_long_floor(PIN(z, -1.0f, 1.0f)*32767.5f);
}

unsigned long compress_real_vector3d_to_int32(real_vector3d const *v)
{
	long i;
	long j;
	long k;

	match_assert(THIS_FILE, 1408, v);
	match_vassert(THIS_FILE, 1417, v->i>=-1.0f && v->i<=1.0f && v->j>=-1.0f && v->j<=1.0f && v->k>=-1.0f && v->k<=1.0f,
		csprintf(temporary, "invalid vector= [%f %f %f] 0x%x%x%x", v->i, v->j, v->k,
		*(unsigned long *)&v->i, *(unsigned long *)&v->j, *(unsigned long *)&v->k));

	i= real_to_long_floor(v->i*1023.5f)&0x7ff;
	j= real_to_long_floor(v->j*1023.5f)&0x7ff;
	k= real_to_long_floor(v->k*511.5f)&0x3ff;

#ifdef _XBOX
	{
		real_vector3d v2;

		uncompress_int32_to_real_vector3d((k<<22) | (j<<11) | i, &v2);
		match_assert(THIS_FILE, 1433, fabs(v2.i - v->i)<0.01f);
		match_assert(THIS_FILE, 1434, fabs(v2.j - v->j)<0.01f);
		match_assert(THIS_FILE, 1435, fabs(v2.k - v->k)<0.01f);
	}
#endif // _XBOX

	return (k<<22) | (j<<11) | i;
}

unsigned long compress_real_vector3d_to_int32_clamp(real_vector3d const *v)
{
	long i;
	long j;
	long k;

	match_assert(THIS_FILE, 1445, v);

	i= real_to_long_floor(PIN(v->i, -1.0f, 1.0f)*1023.5f)&0x7ff;
	j= real_to_long_floor(PIN(v->j, -1.0f, 1.0f)*1023.5f)&0x7ff;
	k= real_to_long_floor(PIN(v->k, -1.0f, 1.0f)*511.5f)&0x3ff;

#ifdef _XBOX
	{
		real_vector3d v2;

		uncompress_int32_to_real_vector3d((k<<22) | (j<<11) | i, &v2);
		match_assert(THIS_FILE, 1462, fabs(v2.i - v->i)<0.01f);
		match_assert(THIS_FILE, 1463, fabs(v2.j - v->j)<0.01f);
		match_assert(THIS_FILE, 1464, fabs(v2.k - v->k)<0.01f);
	}
#endif // _XBOX

	return (k<<22) | (j<<11) | i;
}

real uncompress_int8_to_real(byte i)
{
	return i/255.0f;
}

real uncompress_int16_to_real(short i)
{
	return (2.0f*i + 1.0f)/65535.0f;
}

void uncompress_int32_to_real_vector3d(unsigned long i, real_vector3d *result)
{
	match_assert(THIS_FILE, 1498, result);

	result->i= (((real)(long)((i&0x7ff)<<21))/1048576.0f + 1.0f)/2047.0f;
	i>>= 11;
	result->j= (((real)(long)((i&0x7ff)<<21))/1048576.0f + 1.0f)/2047.0f;
	i>>= 11;
	result->k= (((real)(long)(i<<22))/2097152.0f + 1.0f)/1023.0f;
}
