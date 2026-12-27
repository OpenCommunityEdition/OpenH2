#ifndef __RASTERIZER_XBOX_STENCILSHADOW_COMPUTE_H__
#define __RASTERIZER_XBOX_STENCILSHADOW_COMPUTE_H__
#pragma once

/* ---------- types */

struct rasterizer_light;
struct s_rasterizer_model;

/* ---------- prototypes */

void rasterizer_stencilshadow_isq_cluster_shadow_draw(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long *shared_edge_count, long maximum_shared_edge_count, long *cluster_shared_edge_offsets, unsigned long *shared_edge_visible_bitvector, unsigned long *shared_edge_facing_bitvector, unsigned long *shared_edge_carmack_bitvector);
void rasterizer_stencilshadow_shadows_model_section_draw(void);
void rasterizer_stencilshadow_isq_object_do_skinning_work(long object_index, long region_index);
void rasterizer_stencilshadow_isq_object_do_skinning_work(s_rasterizer_model *model);

#endif // __RASTERIZER_XBOX_STENCILSHADOW_COMPUTE_H__
