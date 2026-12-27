#ifndef __RASTERIZER_XBOX_DYNAMIC_GEOMETRY_H__
#define __RASTERIZER_XBOX_DYNAMIC_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_rasterizer_dynamic_geometry_type_immediate = 0,
	_rasterizer_dynamic_geometry_type_temporary,
	_rasterizer_dynamic_geometry_type_persistent,
	k_number_of_rasterizer_dynamic_geometry_types
};

enum
{
	_rasterizer_dynamic_geometry_usage_raw_primitives = 0,
	_rasterizer_dynamic_geometry_usage_indexed_primitives,
	k_number_of_rasterizer_dynamic_geometry_usages
};

enum
{
	_rasterizer_dynamic_geometry_primitive_type_point_list = 0,
	_rasterizer_dynamic_geometry_primitive_type_line_list,
	_rasterizer_dynamic_geometry_primitive_type_triangle_list,
	_rasterizer_dynamic_geometry_primitive_type_triangle_strip,
	k_number_of_rasterizer_dynamic_geometry_primitive_types,

	/* gone in 2007, for code that is not converted yet */
	_rasterizer_dynamic_geometry_primitive_type_quad_list
};

/* ---------- types */

typedef bool (*dynamic_geometry_builder)(void *data, unsigned long size, void *context);

/* ---------- prototypes */

long rasterizer_dynamic_geometry_new(long type, long usage, long primitive_type, long vertex_declaration_index, long vertex_size, long vertex_count, dynamic_geometry_builder vertex_builder, long index_count, dynamic_geometry_builder index_builder, void *data);
bool rasterizer_dynamic_geometry_build_vertices_default(void *data, unsigned long size, void *context);
#ifdef TAG_BUILD
#ifndef _XBOX
void rasterizer_dynamic_geometry_initialize(void);
void rasterizer_dynamic_geometry_frame_begin(void);
#endif
#endif
void rasterizer_dynamic_geometry_submit_shaders(long shader_index, long implementation_index, long level_of_detail, long layer_index, long pass_index);

#endif // __RASTERIZER_XBOX_DYNAMIC_GEOMETRY_H__
