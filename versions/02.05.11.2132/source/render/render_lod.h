#ifndef __RENDER_LOD_H__
#define __RENDER_LOD_H__
#pragma once

/* ---------- constants */

enum
{
	_render_lod_model_no_shadow_bit = 0,
	_render_lod_model_shadow_only_bit,
	_render_lod_model_shadow_carmack_reverse_bit,
	NUMBER_OF_RENDER_LOD_MODEL_FLAGS
};

/* ---------- forward declarations */

struct s_rasterizer_model;
struct s_render_submission_parameters;
struct s_rendered_model_storage;

/* ---------- types */

/* A limit applies when it is above zero. */
struct s_render_lod_debug_globals
{
	long maximum_CPU_memory_in_kilobytes;
	long maximum_GPU_memory_in_kilobytes;
	real maximum_GPU_frontend_cost;
	bool ignore_cost_benefit;
	long forced_level_of_detail;
	real lod_distance_scale;
};

/* ---------- prototypes */

void render_lod_initialize(void);
void render_lod_frame_begin(long player_window_count);
void render_lod_frame_end(void);
void render_lod_player_window_begin(long player_window_index);
void render_lod_player_window_end(void);
void render_lod_view_begin(void);
void render_lod_view_end(void);
void render_lod_visible_models_begin(void);
void render_lod_visible_models_end(void);
void render_lod_lit_models_begin(void);
void render_lod_lit_models_end(void);
void render_lod_submit_model(void (*build_submission_parameters)(long, unsigned long, s_render_submission_parameters *), long model_index, unsigned long flags);
void rendered_model_storage_initialize(s_rendered_model_storage *storage);
long rendered_models_draw(long scene_type);
s_rasterizer_model *rendered_model_get_rasterizer_model(long rendered_model_index);
bool render_lod_distances_valid(real const *max_distances);
void render_lod_set_default_distances(real *max_distances);
long render_lod_rendered_models_iterate(long scene_type, void (*iterator)(long, long));
void render_lod_profile_display(char *buffer);

/* ---------- globals */

extern s_render_lod_debug_globals render_lod_debug_globals;

#endif // __RENDER_LOD_H__
