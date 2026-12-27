#ifndef __STRUCTURE_CLUSTER_RENDERER_H__
#define __STRUCTURE_CLUSTER_RENDERER_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"
#include "sapien/bit_vector.h"

/* ---------- structures */

union real_rgb_color;

/* ---------- prototypes */

void set_cluster_color(long cluster_index, real_rgb_color const &color);
void reset_cluster_color(long cluster_index);
void reset_all_cluster_colors(void);
void reset_cluster_render_data(void);
void render_cluster_data(bit_vector const &clusters, array_template<real_rgb_color> const &colors, array_template<real> const &alphas, bool render_all_portals);

#endif // __STRUCTURE_CLUSTER_RENDERER_H__
