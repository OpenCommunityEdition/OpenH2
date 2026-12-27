#ifndef __RASTERIZER_XBOX_TRANSPARENT_GEOMETRY_H__
#define __RASTERIZER_XBOX_TRANSPARENT_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct geometry_part;
struct geometry_section;
struct geometry_section_info;
struct render_animation;
struct structure_cluster;
struct structure_cluster_data;

/* ---------- prototypes */

bool rasterizer_transparent_geometry_BAGEL_DOG(geometry_section const *section, geometry_section_info const *section_info, geometry_part const *part, render_animation const *animation, long shader_index, long shader_depth);
void rasterizer_transparent_geometry_TIMBITS(geometry_section const *section, geometry_section_info const *section_info, geometry_part const *part, render_animation const *animation, long shader_index, long shader_depth);
bool rasterizer_transparent_geometry_TACO_SALAD(geometry_section const *section, geometry_section_info const *section_info, geometry_part const *part, render_animation const *animation, long shader_index, long shader_depth);
bool rasterizer_structure_transparent_geometry_draw(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long shader_index, long part_index);

#endif // __RASTERIZER_XBOX_TRANSPARENT_GEOMETRY_H__
