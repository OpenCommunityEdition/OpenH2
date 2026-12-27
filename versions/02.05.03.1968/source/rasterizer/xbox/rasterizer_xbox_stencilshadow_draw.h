#ifndef __RASTERIZER_XBOX_STENCILSHADOW_DRAW_H__
#define __RASTERIZER_XBOX_STENCILSHADOW_DRAW_H__
#pragma once

/* ---------- types */

struct render_model_section;
struct structure_cluster;
struct structure_cluster_data;

/* ---------- prototypes */

void rasterizer_xbox_stencilshadow_draw_initialize(void);
bool rasterizer_render_model_draw_shadow_caps(word *front_indices, word front_index_count, word *back_indices, word back_index_count, render_model_section const *section, void const *skinned_vertices);
bool rasterizer_render_model_draw_stitches(word *indices, word index_count, render_model_section const *section, void const *vertices, bool back);
bool rasterizer_cluster_draw_shadow_caps(structure_cluster const *cluster, structure_cluster_data const *cluster_data, word *indices, word index_count);
bool rasterizer_cluster_draw_stitches(structure_cluster const *cluster, structure_cluster_data const *cluster_data, word *front_indices, word front_index_count, word *back_indices, word back_index_count);
void rasterizer_draw_environment_shadows(void);
void rasterizer_xbox_stencilshadow_set_shadow_pixel_shader(void);
void rasterizer_xbox_stencilshadow_do_screenspace_effects(void);

#endif // __RASTERIZER_XBOX_STENCILSHADOW_DRAW_H__
