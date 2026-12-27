#ifndef __RASTERIZER_XBOX_DYNAVOBGEOM_H__
#define __RASTERIZER_XBOX_DYNAVOBGEOM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct bitmap_data;
struct shader;
union real_point3d;

/* ---------- prototypes */

void rasterizer_submit_legacy_shader(shader const *shader, long bitmap_group_index, long bitmap_index, unsigned long geometry_flags, short sprite_orientation);
#ifdef TAG_BUILD
void rasterizer_dynamic_unlit_geometry_draw_in_the_worst_possible_way(bitmap_data const *primary_map, long dynamic_vertex_buffer_index, long vertex_count, real_point3d const *centroid, unsigned long geometry_flags);
#endif

#endif // __RASTERIZER_XBOX_DYNAVOBGEOM_H__
