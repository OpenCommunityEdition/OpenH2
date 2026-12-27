#ifndef __RASTERIZER_TRANSPARENT_GEOMETRY_H__
#define __RASTERIZER_TRANSPARENT_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

/* The order in which transparent geometry is drawn. The shader decides, except for beams. */
enum
{
	_transparent_sort_layer_water_first = 0,
	_transparent_sort_layer_water,
	_transparent_sort_layer_first,
	_transparent_sort_layer_default
};

enum
{
	k_rasterizer_transparent_node_data_size = 64
};

/* ---------- types */

typedef void (*rasterizer_transparent_render_func)(byte *data);
typedef bool (*rasterizer_transparent_build_vertices_proc)(void *vertices, unsigned long size, void *context);

struct s_rasterizer_transparent_node
{
	long sort_layer;
	real z_sort;
	long sort_order;
	bool has_sort_plane;
	real_plane3d sort_plane;
	rasterizer_transparent_render_func render_func;
	byte render_func_data[k_rasterizer_transparent_node_data_size];
	real_point3d centroid;
	char name[256];
};

/* The render_func_data of the nodes of rasterizer_submit_transparent_dynamic_geometry. */
struct s_rasterizer_transparent_dynamic_node_func_data
{
	rasterizer_transparent_render_func begin_proc;
	rasterizer_transparent_build_vertices_proc build_vertices_proc;
	rasterizer_transparent_render_func end_proc;
	long primitive_type;
	long vertex_declaration_index;
	long vertex_size;
	long vertex_count;
	byte context_data[36];
};

/* ---------- prototypes */

void rasterizer_transparent_geometry_insert_marker(void);
void rasterizer_transparent_geometry_clear_marker(void);
void rasterizer_transparent_geometry_draw(void);
void rasterizer_transparent_geometry_stop(void);

/* A name is only wanted when global_rasterizer_state.transparent_node_names_enabled is set. */
bool rasterizer_submit_transparent_geometry(rasterizer_transparent_render_func render_func, void *render_func_data, long render_func_data_size, real_point3d const *centroid, char const *name);

s_rasterizer_transparent_node *rasterizer_transparent_geometry_new_node(void);
real_plane3d const *rasterizer_transparent_geometry_lookup_sort_plane(short section_index, short part_index, bool instanced_geometry);
bool rasterizer_submit_transparent_dynamic_geometry(rasterizer_transparent_render_func begin_proc, rasterizer_transparent_build_vertices_proc build_vertices_proc, rasterizer_transparent_render_func end_proc, long primitive_type, long vertex_declaration_index, long vertex_size, long vertex_count, void *context, long context_size, real_point3d const *centroid, char const *name);
void rasterizer_transparent_geometry_nodes_clear(void);
void rasterizer_transparent_geometry_initialize_for_new_structure_bsp(void);
void rasterizer_transparent_geometry_dispose_from_old_structure_bsp(void);
bool rasterizer_transparent_geometry_initialize(void);
void rasterizer_transparent_geometry_begin(void);
void rasterizer_transparent_geometry_end(void);
void rasterizer_transparent_geometry_reset(void);
void rasterizer_transparent_geometry_dispose(void);

/* ---------- inline code */

/* Water goes first. */
inline long calculate_transparent_sort_layer(bool water, bool sort_first)
{
	long sort_layer = _transparent_sort_layer_default;

	if (water)
	{
		sort_layer = sort_first ? _transparent_sort_layer_water_first : _transparent_sort_layer_water;
	}
	else if (sort_first)
	{
		sort_layer = _transparent_sort_layer_first;
	}

	return sort_layer;
}

#endif // __RASTERIZER_TRANSPARENT_GEOMETRY_H__
