#ifndef __RASTERIZER_TRANSPARENT_GEOMETRY_H__
#define __RASTERIZER_TRANSPARENT_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_rasterizer_transparent_node_data_size = 64
};

/* ---------- types */

typedef void (*rasterizer_transparent_render_func)(byte *data);

struct s_rasterizer_transparent_node
{
	long sort_layer;
	real z_sort;
	long sort_order;
	rasterizer_transparent_render_func render_func;
	byte render_func_data[k_rasterizer_transparent_node_data_size];
	real_point3d centroid;
	char name[256];
};

/* ---------- prototypes */

void rasterizer_transparent_geometry_draw(bool skip);
void rasterizer_transparent_geometry_draw_unsorted(bool skip);
void rasterizer_transparent_geometry_stop(void);

bool rasterizer_submit_transparent_geometry(rasterizer_transparent_render_func render_func, void *render_func_data, long render_func_data_size, real_point3d const *centroid, char const *name);

s_rasterizer_transparent_node *rasterizer_transparent_geometry_new_node(void);
bool rasterizer_transparent_geometry_initialize(void);
void rasterizer_transparent_geometry_begin(void);
void rasterizer_transparent_geometry_end(void);
void rasterizer_transparent_geometry_dispose(void);

#endif // __RASTERIZER_TRANSPARENT_GEOMETRY_H__
