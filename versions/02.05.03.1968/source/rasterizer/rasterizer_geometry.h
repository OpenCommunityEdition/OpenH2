#ifndef __RASTERIZER_GEOMETRY_H__
#define __RASTERIZER_GEOMETRY_H__
#pragma once

/* ---------- constants */

/* what is left of the vertex types from before the vertex declarations */
enum
{
	_OLD_rasterizer_vertex_type_dynamic_unlit = 0,
	_OLD_rasterizer_vertex_type_dynamic_screen,
	_OLD_rasterizer_vertex_type_debug,
	NUMBER_OF_OLD_RASTERIZER_VERTEX_TYPES
};

/* ---------- prototypes */

long OLD_rasterizer_vertex_get_size_from_type(long type);

#endif // __RASTERIZER_GEOMETRY_H__
