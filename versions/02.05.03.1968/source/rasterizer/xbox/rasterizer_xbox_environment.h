#ifndef __RASTERIZER_XBOX_ENVIRONMENT_H__
#define __RASTERIZER_XBOX_ENVIRONMENT_H__
#pragma once

/* ---------- types */

struct structure_cluster;
struct structure_cluster_data;

/* ---------- prototypes */

void environment_dpndnt_setup_shader(void);
void environment_dpndnt_light_shader(void);
void environment_lightmap_shader(bool immediate);
void environment_lightmaps_begin_pass(void);
bool environment_lightmaps_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
void environment_lightmaps_end_pass(void);
void rasterizer_xbox_stencilshadow_draw_environment_bump(void);
void rasterizer_xbox_stencilshadow_draw_environment_texaccum(void);
void rasterizer_xbox_stencilshadow_draw_environment_debug_view(void);
void rasterizer_xbox_stencilshadow_draw_environment_dpndnt_setup(void);
void rasterizer_xbox_stencilshadow_draw_environment_dpndnt_light(void);
void rasterizer_xbox_stencilshadow_draw_environment_env_dprs(void);
void rasterizer_xbox_stencilshadow_draw_environment_emissive(void);
void rasterizer_xbox_stencilshadow_draw_environment_fog(void);
void rasterizer_xbox_stencilshadow_draw_environment_lightmaps(void);
void rasterizer_xbox_stencilshadow_draw_environment_dof_prepare(void);
void rasterizer_xbox_stencilshadow_draw_environment_transparent(void);
void rasterize_environment_strip(long shader_index, long scene_type, long level_of_detail, long layer_index, long pass_index, long strip_reference);

#endif // __RASTERIZER_XBOX_ENVIRONMENT_H__
