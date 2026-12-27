#ifndef __RENDER_DEBUG_STRUCTURE_H__
#define __RENDER_DEBUG_STRUCTURE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void render_debug_structure_draw(void);
void render_debug_structure_cluster_visibility(long setting);
void render_debug_structure_cluster_fog(long setting);
void render_debug_structure_fog_plane(long setting);
void render_debug_structure_fog_plane_infinite_extent(long setting);
void render_debug_structure_fog_zone(long setting);
void render_debug_structure_fog_zone_floodfill(long setting);
void render_debug_structure_all_fog_planes(bool enabled);
void render_debug_structure_all_cluster_errors(bool enabled);
void render_debug_structure_line_opacity(real min_opacity, real max_opacity, real min_distance, real max_distance);
void render_debug_structure_text_opacity(real min_opacity, real max_opacity, real min_distance, real max_distance);
void render_debug_structure_opacity(real min_opacity, real max_opacity, real min_distance, real max_distance);
void render_debug_structure_non_occluded_fog_planes(bool enabled);

#endif // __RENDER_DEBUG_STRUCTURE_H__
